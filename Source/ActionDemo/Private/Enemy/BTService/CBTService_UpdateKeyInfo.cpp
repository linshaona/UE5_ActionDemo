// make by linshao

#include "Enemy/BTService/CBTService_UpdateKeyInfo.h"

#include "AIController.h"
#include "AbilitySystem/CBaseAttributeSet.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Character/CBaseCharacter.h"
#include "Character/CBaseEnemyCharacter.h"
#include "Components/CThreatComponent.h"
#include "Enemy/CBTBlackboardKeys.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Perception/AIPerceptionComponent.h"
#include "Utils/CGameFunctionLibrary.h"

UCBTService_UpdateKeyInfo::UCBTService_UpdateKeyInfo()
{
	NodeName = TEXT("Update Key Info");

	// 激活即解析 + tick 持续刷新（Interval 走 UBTService 默认 0.5s，树上可按需调）
	bNotifyBecomeRelevant = true;
	bNotifyTick = true;

	// 输出键限定类型：编辑器下拉只列对应类型键，防选错类型静默失效
	TargetActorKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UCBTService_UpdateKeyInfo, TargetActorKey), AActor::StaticClass());
	TargetDistanceKey.AddFloatFilter(this, GET_MEMBER_NAME_CHECKED(UCBTService_UpdateKeyInfo, TargetDistanceKey));
	TargetLocationKey.AddVectorFilter(this, GET_MEMBER_NAME_CHECKED(UCBTService_UpdateKeyInfo, TargetLocationKey));

	HealthPercentKey.AddFloatFilter(this, GET_MEMBER_NAME_CHECKED(UCBTService_UpdateKeyInfo, HealthPercentKey));
	HealthPercentKey.SelectedKeyName = CBTBlackboardKeys::HealthPercent;
	HealthPercentKey.AllowNoneAsValue(true);
}

TArray<AActor*> UCBTService_UpdateKeyInfo::CollectViableTargets(AActor* QueryActor,
                                                                const bool bPerceptionFirst,
                                                                const bool bFallbackNearestPlayer)
{
	TArray<AActor*> Targets;
	if (!QueryActor)
	{
		return Targets;
	}

	// 候选过滤：可伤的存活角色（阵营语义交 CanDamage——协作/PvP/单机全模式正确）
	const auto IsViableTarget = [QueryActor](const AActor* Candidate) -> bool
	{
		if (!Candidate)
		{
			return false;
		}
		const ACBaseCharacter* CandidateCharacter = Cast<ACBaseCharacter>(Candidate);
		if (!CandidateCharacter || !CandidateCharacter->GetAlive())
		{
			return false;
		}
		return UCGameFunctionLibrary::CanDamage(QueryActor, Candidate);
	};

	// 1. 优先：控制器 Perception 当前感知中的可伤目标（主导感官=视觉）
	if (bPerceptionFirst)
	{
		const APawn* QueryPawn = Cast<APawn>(QueryActor);
		AAIController* QueryController = QueryPawn ? Cast<AAIController>(QueryPawn->GetController()) : nullptr;
		if (QueryController)
		{
			if (UAIPerceptionComponent* Perception = QueryController->GetAIPerceptionComponent())
			{
				TArray<AActor*> PerceivedActors;
				Perception->GetCurrentlyPerceivedActors(Perception->GetDominantSense(), PerceivedActors);

				for (AActor* Perceived : PerceivedActors)
				{
					if (IsViableTarget(Perceived))
					{
						Targets.Add(Perceived);
					}
				}
			}
		}
	}

	// 2. 兜底：感知为空时收集全部存活玩家 Pawn（Boss 开战必有玩家，无潜行机制下的可靠目标源）
	if (Targets.IsEmpty() && bFallbackNearestPlayer)
	{
		UWorld* World = QueryActor->GetWorld();
		for (int32 PlayerIndex = 0; World; ++PlayerIndex)
		{
			APlayerController* PlayerController = UGameplayStatics::GetPlayerController(World, PlayerIndex);
			if (!PlayerController)
			{
				break;
			}

			AActor* PlayerPawn = PlayerController->GetPawn();
			if (IsViableTarget(PlayerPawn))
			{
				Targets.Add(PlayerPawn);
			}
		}
	}

	return Targets;
}

FVector UCBTService_UpdateKeyInfo::PickTargetStrikeLocation(AActor* QueryActor, const FVector& FromLocation,
                                                            bool bPickNearest, float ScatterRadius,
                                                            bool& bOutHasTarget)
{
	bOutHasTarget = false;

	// 目标位置零向量 = "无目标"哨兵（消费方一致约定），选不出来保持零
	FVector ResultLocation = FVector::ZeroVector;
	AActor* PickedTarget = nullptr;

	if (bPickNearest)
	{
		// 最近规则：取离基准点最近的可伤目标（WaitStrike 悬停朝向 / BT 最近目标同规则）
		float BestDistSq = TNumericLimits<float>::Max();
		for (AActor* Candidate : CollectViableTargets(QueryActor))
		{
			const float DistSq = FVector::DistSquared(FromLocation, Candidate->GetActorLocation());
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				PickedTarget = Candidate;
			}
		}
	}
	else
	{
		// 弹幕分摊语义：均匀随机抽取（WaitStrike 起飞锁定原公式——多发弹落点互不相同、coop 分摊各玩家）
		const TArray<AActor*> Candidates = CollectViableTargets(QueryActor);
		if (Candidates.Num() > 0)
		{
			PickedTarget = Candidates[FMath::RandRange(0, Candidates.Num() - 1)];
		}
	}

	if (PickedTarget)
	{
		ResultLocation = PickedTarget->GetActorLocation();

		// 落点散布：目标位置周围水平面内均匀随机（角度均匀 + 半径开方防中心聚簇）
		if (ScatterRadius > 0.0f)
		{
			const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
			const float Radius = ScatterRadius * FMath::Sqrt(FMath::FRand());
			ResultLocation += FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.0f);
		}

		bOutHasTarget = true;
	}

	return ResultLocation;
}

void UCBTService_UpdateKeyInfo::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Super::OnBecomeRelevant(OwnerComp, NodeMemory);
	RefreshKeyInfo(OwnerComp);
}

void UCBTService_UpdateKeyInfo::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);
	RefreshKeyInfo(OwnerComp);
}

void UCBTService_UpdateKeyInfo::RefreshKeyInfo(UBehaviorTreeComponent& OwnerComp)
{
	UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	AAIController* AIOwner = OwnerComp.GetAIOwner();
	APawn* ControlledPawn = AIOwner ? AIOwner->GetPawn() : nullptr;
	if (!Blackboard || !ControlledPawn)
	{
		return;
	}

	// 更新自身血量百分比（即使当前无目标也同步更新；黑板未建此键时跳过）
	if (HealthPercentKey.SelectedKeyName != NAME_None &&
		Blackboard->GetKeyID(HealthPercentKey.SelectedKeyName) != FBlackboard::InvalidKey)
	{
		float HealthPct = 1.0f;
		if (const ACBaseCharacter* SelfCharacter = Cast<ACBaseCharacter>(ControlledPawn))
		{
			if (const UCBaseAttributeSet* BaseAS = Cast<UCBaseAttributeSet>(SelfCharacter->GetAttributeSet()))
			{
				const float MaxHealth = BaseAS->GetMaxHealth();
				if (MaxHealth > 0.0f)
				{
					HealthPct = FMath::Clamp(BaseAS->GetHealth() / MaxHealth, 0.0f, 1.0f);
				}
			}
		}
		Blackboard->SetValueAsFloat(HealthPercentKey.SelectedKeyName, HealthPct);
	}

	AActor* Target = nullptr;
	float BestDistanceSq = TNumericLimits<float>::Max();

	// 0. 威胁档（伤害仇恨，Boss 默认开）：威胁最高者为目标（滞回防抖在组件内）。
	// 组件未挂/未启用消费/威胁表空时回落既有解析档——开战前无人输出、BossIntro 演出期
	// CanDamage 拒绝零记录，天然走兜底，行为与历史一致
	if (bUseThreatPriority)
	{
		if (const ACBaseEnemyCharacter* EnemyPawn = Cast<ACBaseEnemyCharacter>(ControlledPawn))
		{
			if (UCThreatComponent* ThreatComponent = EnemyPawn->GetThreatComponent())
			{
				if (ThreatComponent->bThreatTargetingEnabled)
				{
					AActor* ThreatTarget = ThreatComponent->GetPreferredTarget();
					// 组件已过滤指针有效/存活，这里补阵营语义（CanDamage）——模式级防御，
					// 与 CollectViableTargets 的过滤口径对齐
					if (ThreatTarget && UCGameFunctionLibrary::CanDamage(ControlledPawn, ThreatTarget))
					{
						Target = ThreatTarget;
						BestDistanceSq = FVector::DistSquared(ControlledPawn->GetActorLocation(), ThreatTarget->GetActorLocation());
					}
				}
			}
		}
	}

	if (!Target)
	{
		// 共享解析器收集全部有效目标（与远程弹体 WaitStrike 起飞锁定同源），服务侧取最近者写黑板
		const TArray<AActor*> Candidates = CollectViableTargets(ControlledPawn, bUsePerceptionFirst, bFallbackToNearestPlayer);
		for (AActor* Candidate : Candidates)
		{
			const float DistanceSq = FVector::DistSquared(ControlledPawn->GetActorLocation(), Candidate->GetActorLocation());
			if (DistanceSq < BestDistanceSq)
			{
				BestDistanceSq = DistanceSq;
				Target = Candidate;
			}
		}
	}

	// 写黑板：有目标写三键；无目标清 Actor 键 + 距离 -1 + 位置零向量（Is Set/算术装饰器自然失效）
	if (Target)
	{
		Blackboard->SetValueAsObject(TargetActorKey.SelectedKeyName, Target);
		Blackboard->SetValueAsFloat(TargetDistanceKey.SelectedKeyName,
		                            FMath::Sqrt(BestDistanceSq));
		Blackboard->SetValueAsVector(TargetLocationKey.SelectedKeyName, Target->GetActorLocation());
	}
	else
	{
		Blackboard->SetValueAsObject(TargetActorKey.SelectedKeyName, nullptr);
		Blackboard->SetValueAsFloat(TargetDistanceKey.SelectedKeyName, -1.0f);
		Blackboard->SetValueAsVector(TargetLocationKey.SelectedKeyName, FVector::ZeroVector);
	}
}
