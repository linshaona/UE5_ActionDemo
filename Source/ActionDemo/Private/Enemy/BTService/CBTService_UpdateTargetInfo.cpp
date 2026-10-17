// make by linshao

#include "Enemy/BTService/CBTService_UpdateTargetInfo.h"

#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Character/CBaseCharacter.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Perception/AIPerceptionComponent.h"
#include "Utils/CGameFunctionLibrary.h"

UCBTService_UpdateTargetInfo::UCBTService_UpdateTargetInfo()
{
	NodeName = TEXT("Update Target Info");

	// 激活即解析 + tick 持续刷新（Interval 走 UBTService 默认 0.5s，树上可按需调）
	bNotifyBecomeRelevant = true;
	bNotifyTick = true;

	// 输出键限定类型：编辑器下拉只列对应类型键，防选错类型静默失效
	TargetActorKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UCBTService_UpdateTargetInfo, TargetActorKey), AActor::StaticClass());
	TargetDistanceKey.AddFloatFilter(this, GET_MEMBER_NAME_CHECKED(UCBTService_UpdateTargetInfo, TargetDistanceKey));
	TargetLocationKey.AddVectorFilter(this, GET_MEMBER_NAME_CHECKED(UCBTService_UpdateTargetInfo, TargetLocationKey));
}

TArray<AActor*> UCBTService_UpdateTargetInfo::CollectViableTargets(AActor* QueryActor,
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

void UCBTService_UpdateTargetInfo::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Super::OnBecomeRelevant(OwnerComp, NodeMemory);
	RefreshTargetInfo(OwnerComp);
}

void UCBTService_UpdateTargetInfo::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);
	RefreshTargetInfo(OwnerComp);
}

void UCBTService_UpdateTargetInfo::RefreshTargetInfo(UBehaviorTreeComponent& OwnerComp)
{
	UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	AAIController* AIOwner = OwnerComp.GetAIOwner();
	APawn* ControlledPawn = AIOwner ? AIOwner->GetPawn() : nullptr;
	if (!Blackboard || !ControlledPawn)
	{
		return;
	}

	// 共享解析器收集全部有效目标（与远程弹体 WaitStrike 起飞锁定同源），服务侧取最近者写黑板
	const TArray<AActor*> Candidates = CollectViableTargets(ControlledPawn, bUsePerceptionFirst, bFallbackToNearestPlayer);

	AActor* Target = nullptr;
	float BestDistanceSq = TNumericLimits<float>::Max();
	for (AActor* Candidate : Candidates)
	{
		const float DistanceSq = FVector::DistSquared(ControlledPawn->GetActorLocation(), Candidate->GetActorLocation());
		if (DistanceSq < BestDistanceSq)
		{
			BestDistanceSq = DistanceSq;
			Target = Candidate;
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
