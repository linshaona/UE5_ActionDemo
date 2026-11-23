// make by linshao

#include "AbilitySystem/Abilities/Enemy/CEnemyDashAttack.h"

#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Character/CBaseEnemyCharacter.h"
#include "Engine/World.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

UCEnemyDashAttack::UCEnemyDashAttack()
{
	// 无 Tick 需求：距离/落地判定由 Timer 驱动（UGameplayAbility 无 Tick 能力）
}

namespace
{
	// 突进期间让冲刺者胶囊忽略所有玩家胶囊：突进落点锁的是玩家位置，高速砸进/冲进玩家胶囊
	// 会被双方胶囊的 Blocking 阻挡解析弹飞。MoveIgnoreActors 只影响冲刺者自身的移动扫掠
	// （穿过玩家不触发阻挡解析），玩家侧与其余角色间碰撞语义不变；
	// GA 结束（收招/打断/死亡全路径走 EndAbility）恢复，常规推挤照旧——
	// 恢复时若仍与玩家重叠，按行走速度做常规去穿插（轻微推开，非高速弹飞）
	void SetDashIgnorePlayerCapsules(ACharacter* DashCharacter, bool bIgnore)
	{
		if (!DashCharacter || !DashCharacter->GetCapsuleComponent()) return;
		const UWorld* World = DashCharacter->GetWorld();
		if (!World) return;

		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APawn* PlayerPawn = It->Get() ? It->Get()->GetPawn() : nullptr;
			if (!PlayerPawn || PlayerPawn == DashCharacter) continue;

			if (bIgnore)
			{
				DashCharacter->GetCapsuleComponent()->MoveIgnoreActors.AddUnique(PlayerPawn);
			}
			else
			{
				DashCharacter->GetCapsuleComponent()->MoveIgnoreActors.Remove(PlayerPawn);
			}
		}
	}
}

AActor* UCEnemyDashAttack::ResolveDashTarget(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	const UWorld* World = Avatar ? Avatar->GetWorld() : nullptr;
	if (!Avatar || !World)
	{
		return nullptr;
	}

	AActor* BestTarget = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		if (!Pawn)
		{
			continue;
		}
		const float Distance = FVector::Dist(Pawn->GetActorLocation(), Avatar->GetActorLocation());
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			BestTarget = Pawn;
		}
	}
	return BestTarget;
}

bool UCEnemyDashAttack::ResolveDashLockLocation(FVector& OutLockLocation) const
{
	if (!bUseBlackboardDashLockLocation || DashLockLocationKeyName == NAME_None)
	{
		return false;
	}

	const ACBaseEnemyCharacter* EnemyCharacter = Cast<ACBaseEnemyCharacter>(GetAvatarActorFromActorInfo());
	if (!EnemyCharacter)
	{
		return false;
	}

	const AAIController* AIController = Cast<AAIController>(EnemyCharacter->GetController());
	const UBlackboardComponent* Blackboard = AIController ? AIController->GetBlackboardComponent() : nullptr;
	if (!Blackboard)
	{
		return false;
	}

	// Vector 键沿用零向量=无锁约定（Wraith ResolveAimLocation 同款）
	const FBlackboard::FKey LockKey = Blackboard->GetKeyID(DashLockLocationKeyName);
	return Blackboard->GetLocationFromEntry(LockKey, OutLockLocation) && !OutLockLocation.IsZero();
}

void UCEnemyDashAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                        const FGameplayAbilityActorInfo* ActorInfo,
                                        const FGameplayAbilityActivationInfo ActivationInfo,
                                        const FGameplayEventData* TriggerEventData)
{
	// 每次激活重置退出状态（InstancedPerActor 复用同一实例）
	bDashLaunched = false;
	bDashExited = false;
	bObservedAirborne = false;
	DashStartLocation = FVector::ZeroVector;
	DashStartTime = 0.0f;
	LastDashTickTime = 0.0f;

	// 蒙太奇播放与命中结算沿用普攻；提交失败时父类已 EndAbility
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	if (!IsActive())
	{
		return;
	}

	ACharacter* DashCharacter = Cast<ACharacter>(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr);
	if (!DashCharacter)
	{
		// 无 Avatar：不出位移，直接收招（避免蒙太奇空播一遍又退不出距离判定）
		HandleDashExit(TEXT("NoTarget"));
		return;
	}

	// 突进位移形态由子类钩子决定（基类默认=弧线 Launch）；目标位置激活瞬间锁定。
	// 黑板锁点优先（BT 服务写的快照——多段突进冲同一点不重瞄），键无效回退最近玩家解析
	const FVector StartLoc = DashCharacter->GetActorLocation();
	FVector EndLoc;
	if (ResolveDashLockLocation(EndLoc))
	{
		UE_LOG(LogTemp, Display, TEXT("[%s] Dash using locked location (dist: %d)"),
			*GetNameSafe(DashCharacter), FMath::RoundToInt(FVector::Dist(StartLoc, EndLoc)));
	}
	else
	{
		AActor* DashTarget = ResolveDashTarget(ActorInfo);
		if (!DashTarget)
		{
			// 无目标：不出位移，直接收招（避免蒙太奇空播一遍又退不出距离判定）
			HandleDashExit(TEXT("NoTarget"));
			return;
		}
		EndLoc = DashTarget->GetActorLocation();
	}

	UE_LOG(LogTemp, Display, TEXT("[%s] Dash target distance: %d"),
		*GetNameSafe(DashCharacter), FMath::RoundToInt(FVector::Dist(StartLoc, EndLoc)));

	if (!LaunchDashMovement(DashCharacter, StartLoc, EndLoc))
	{
		// 解算失败（落点不可达/参数非法）：不出位移，直接收招
		HandleDashExit(TEXT("SolveFailed"));
		return;
	}

	DashStartLocation = StartLoc;
	bDashLaunched = true;
	DashStartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	LastDashTickTime = DashStartTime;

	// 突进全程胶囊忽略玩家（防落点重叠弹飞）；EndAbility 全路径恢复
	SetDashIgnorePlayerCapsules(DashCharacter, true);

	// 距离/落地判定轮询（30Hz；判定内部再做权威端守卫，避免客户端抢跳 section）
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(DashProgressTimerHandle, this,
			&ThisClass::OnDashProgressTick, 1.0f / 30.0f, true);
	}
}

bool UCEnemyDashAttack::LaunchDashMovement(ACharacter* DashCharacter, const FVector& StartLoc, const FVector& TargetLoc)
{
	// 默认形态：CustomArc 弧线（XY/Z 全覆盖，目标中途移动不跟踪，飞行时长由弧线数学决定）
	FVector LaunchVelocity;
	if (!UGameplayStatics::SuggestProjectileVelocity_CustomArc(this, LaunchVelocity, StartLoc, TargetLoc, 0.f, DashArcParam))
	{
		return false;
	}
	DashCharacter->LaunchCharacter(LaunchVelocity, true, true);
	return true;
}

void UCEnemyDashAttack::OnDashProgressTick()
{
	if (!IsDashInProgress()) return;

	// 距离/落地判定只在权威端做（客户端跳 section 会与服务器不同步）
	AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Avatar || !Avatar->HasAuthority()) return;

	// ---- 推进钩子 ----
	// 子类弹道逻辑（直线加速写速度/顶点拦截下砸等）随同一 tick 走；钩子内可触发收招
	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;
	const float DeltaSeconds = FMath::Max(Now - LastDashTickTime, 0.0f);
	LastDashTickTime = Now;
	UpdateDashMovement(DeltaSeconds);
	if (!IsDashInProgress())
	{
		return;
	}

	// ---- 超时兜底（最高优先级）----
	// 三条条件都可能在极端配置下不成立（如贴地突进无滞空 + 距离未达上限 + 全程未命中），
	// 而蒙太奇若被外部事件卡在中间段就会永远退不出。给突进一个硬上限，到点强制收招。
	if (DashMaxDuration > 0.0f)
	{
		const float Elapsed = World ? World->GetTimeSeconds() - DashStartTime : 0.0f;
		if (Elapsed >= DashMaxDuration)
		{
			HandleDashExit(TEXT("Timeout"));
			return;
		}
	}

	// ---- 距离退出 ----
	if (bExitOnMaxDistance && MaxDashDistance > 0.0f)
	{
		// 水平距离：弹道含 Z 分量，用 3D 距离会因弧顶抬升提前触发
		if (FVector::Dist2D(DashStartLocation, Avatar->GetActorLocation()) >= MaxDashDistance)
		{
			HandleDashExit(TEXT("MaxDistance"));
			return;
		}
	}

	// ---- 落地退出 ----
	if (bExitOnLand)
	{
		const ACharacter* DashCharacter = Cast<ACharacter>(Avatar);
		const UCharacterMovementComponent* Movement = DashCharacter ? DashCharacter->GetCharacterMovement() : nullptr;
		if (Movement)
		{
			const bool bAirborne = Movement->IsFalling();
			if (bAirborne)
			{
				// 记录已进入滞空：只有先飞过、再落地才算"弧线走完"
				bObservedAirborne = true;
			}
			else if (bObservedAirborne)
			{
				// 之前在空中，现在不落体 = 已落地
				HandleDashExit(TEXT("Landed"));
			}
		}
	}
}

bool UCEnemyDashAttack::IsDashInProgress() const
{
	return bDashLaunched && !bDashExited && IsActive();
}

void UCEnemyDashAttack::HandleDashExit(const FString& Reason)
{
	if (bDashExited) return;
	bDashExited = true;

	// 停表：收招后不再轮询
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DashProgressTimerHandle);
	}

	// 跳 section 后由蒙太奇自然播到尾段，结束走父类 OnMontageCompleted -> EndAbility，
	// 由父类统一摘 Attacking 标签（不在此直接 EndAbility，保证收招动画播完）。
	// 仅当蒙太奇确实带该 section 才跳：Boris 的 dash 蒙太奇没有 'End' 段，缺段时
	// 跳转只会刷 LogAnimMontage Warning 且行为本就退化为本来的自然播到尾——
	// 这里显式跳过跳转，消除日志噪音（能力生命周期两条路径完全一致）
	bool bHasEndSection = false;
	if (UAnimInstance* AnimInstance = CurrentActorInfo ? CurrentActorInfo->GetAnimInstance() : nullptr)
	{
		if (const UAnimMontage* ActiveMontage = AnimInstance->GetCurrentActiveMontage())
		{
			for (const FCompositeSection& Section : ActiveMontage->CompositeSections)
			{
				if (Section.SectionName == DashEndSection)
				{
					bHasEndSection = true;
					break;
				}
			}
		}
	}
	if (bHasEndSection)
	{
		MontageJumpToSection(DashEndSection);
	}

	UE_LOG(LogTemp, Display, TEXT("[%s] Dash exit -> section '%s' (reason: %s%s)"),
		*GetNameSafe(GetAvatarActorFromActorInfo()), *DashEndSection.ToString(), *Reason,
		bHasEndSection ? TEXT("") : TEXT("; montage has no such section, play to end"));
}

void UCEnemyDashAttack::OnHitEventReceived(FGameplayEventData Payload)
{
	// 命中事件先交给父类（父类转发 OnAttackHit -> BlueprintNativeEvent -> 统一伤害结算）
	Super::OnHitEventReceived(Payload);

	// 命中有效目标才收招（挥空不断招，否则判定窗口第一帧就断）。
	// 走 OnHitEventReceived 而非覆写 OnAttackHit_Implementation：
	// 后者是 BlueprintNativeEvent 的 native 体，派生类重新声明会与 UHT 生成的 thunk 冲突。
	// 注意：FGameplayEventData::Target 是 TObjectPtr<const AActor>，用 nullptr 判空而非 IsValid()
	if (bExitOnHit && Payload.Target != nullptr)
	{
		HandleDashExit(TEXT("Hit"));
	}
}

void UCEnemyDashAttack::EndAbility(const FGameplayAbilitySpecHandle Handle,
                                   const FGameplayAbilityActorInfo* ActorInfo,
                                   const FGameplayAbilityActivationInfo ActivationInfo,
                                   bool bReplicateEndAbility,
                                   bool bWasCancelled)
{
	// 清理轮询定时器（结束/被打断/死亡时必须停表，否则悬挂回调到已结束的 GA）
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DashProgressTimerHandle);
	}

	// 恢复与玩家胶囊的常规碰撞（avatar 已销毁时跳过——组件随角色一同销毁，无需清理）
	SetDashIgnorePlayerCapsules(Cast<ACharacter>(GetAvatarActorFromActorInfo()), false);

	// 退出状态复位，避免下次激活残留
	bDashLaunched = false;
	bDashExited = false;
	bObservedAirborne = false;
	DashStartLocation = FVector::ZeroVector;
	DashStartTime = 0.0f;
	LastDashTickTime = 0.0f;

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
