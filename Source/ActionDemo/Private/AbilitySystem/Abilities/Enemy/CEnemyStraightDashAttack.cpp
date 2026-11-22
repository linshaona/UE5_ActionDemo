// make by linshao

#include "AbilitySystem/Abilities/Enemy/CEnemyStraightDashAttack.h"

#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

UCEnemyStraightDashAttack::UCEnemyStraightDashAttack()
{
	// 直线突进默认启用锁点窗口：一次决策的多段突进冲同一快照位置（冲"残影"），
	// 不逐段重瞄最近玩家当前位置——突进从追踪变成可读、可走位躲开的威胁
	bLockDashTargetLocation = true;
}

bool UCEnemyStraightDashAttack::LaunchDashMovement(ACharacter* DashCharacter, const FVector& StartLoc, const FVector& TargetLoc)
{
	UCharacterMovementComponent* Movement = DashCharacter ? DashCharacter->GetCharacterMovement() : nullptr;
	if (!Movement)
	{
		return false;
	}

	// 水平方向激活瞬间锁定（与基类弧线一致：不跟踪目标移动）
	DashDirection = TargetLoc - StartLoc;
	DashDirection.Z = 0.f;
	if (DashDirection.IsNearlyZero())
	{
		// 目标在正上/下方：无水平方向可突
		return false;
	}
	DashDirection.Normalize();

	// 直线轨迹托管：Flying 豁免重力/地面摩擦/坡度，速度完全由推进钩子控制。
	// restore 惯例同 AwaitBattle 冻结（save/restore + MOVE_None 兜底 Walking）
	PreDashMovementMode = Movement->MovementMode;
	bMovementModeSaved = true;
	Movement->StopMovementImmediately();
	Movement->SetMovementMode(MOVE_Flying);

	CurrentDashSpeed = DashStartSpeed;
	BlockedTickCount = 0;
	LastTickLocation = StartLoc;
	Movement->Velocity = DashDirection * CurrentDashSpeed;
	return true;
}

void UCEnemyStraightDashAttack::UpdateDashMovement(float DeltaSeconds)
{
	ACharacter* DashCharacter = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	UCharacterMovementComponent* Movement = DashCharacter ? DashCharacter->GetCharacterMovement() : nullptr;
	if (!Movement)
	{
		return;
	}

	// 加速推进（封顶）；速度只写权威端，CMC 常规复制/单机直效
	CurrentDashSpeed = FMath::Min(CurrentDashSpeed + DashAcceleration * DeltaSeconds, DashMaxSpeed);
	Movement->Velocity = DashDirection * CurrentDashSpeed;

	// 卡墙检测：实际位移持续远低于预期（撞墙推不进）即收招。
	// 单帧阈值放宽到 25% + 连续 3 帧，避免台阶/瞬时减速误判
	const FVector CurrentLoc = DashCharacter->GetActorLocation();
	const float ExpectedDist = CurrentDashSpeed * DeltaSeconds;
	const float ActualDist = FVector::Dist2D(CurrentLoc, LastTickLocation);
	LastTickLocation = CurrentLoc;
	if (ExpectedDist > 1.f && ActualDist < ExpectedDist * 0.25f)
	{
		if (++BlockedTickCount >= 3)
		{
			HandleDashExit(TEXT("Blocked"));
			return;
		}
	}
	else
	{
		BlockedTickCount = 0;
	}

	// 抵达锁点退出：当前位置已冲过本次锁定的目标点即收招——锁点语义是冲到"残影"为止，
	// 不对着空气滑满 MaxDashDistance。点积 >= 0 = 已到达/越过锁定点沿突进方向的投影
	if (bActiveDashTargetLocked &&
		FVector::DotProduct(CurrentLoc - ActiveDashTargetLocation, DashDirection) >= 0.f)
	{
		HandleDashExit(TEXT("ReachedLockedLocation"));
	}
}

void UCEnemyStraightDashAttack::HandleDashExit(const FString& Reason)
{
	Super::HandleDashExit(Reason);

	// 收招即恢复移动模式：收招尾段蒙太奇期间不再推进，Flying 残留速度会让角色继续滑行
	RestoreMovementMode();
}

void UCEnemyStraightDashAttack::EndAbility(const FGameplayAbilitySpecHandle Handle,
                                          const FGameplayAbilityActorInfo* ActorInfo,
                                          const FGameplayAbilityActivationInfo ActivationInfo,
                                          bool bReplicateEndAbility,
                                          bool bWasCancelled)
{
	// 被打断（HitReact/Dead 取消）时 HandleDashExit 可能没走到，此处兜底恢复
	RestoreMovementMode();

	DashDirection = FVector::ZeroVector;
	CurrentDashSpeed = 0.f;
	LastTickLocation = FVector::ZeroVector;
	BlockedTickCount = 0;

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UCEnemyStraightDashAttack::RestoreMovementMode()
{
	ACharacter* DashCharacter = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	UCharacterMovementComponent* Movement = DashCharacter ? DashCharacter->GetCharacterMovement() : nullptr;
	if (!Movement || !bMovementModeSaved)
	{
		return;
	}

	// 兜底语义同 AwaitBattle：冻结态(MOVE_None)进入的突进恢复到 Walking 而不是 None
	const EMovementMode RestoreMode = PreDashMovementMode == MOVE_None ? MOVE_Walking : PreDashMovementMode.GetValue();
	Movement->StopMovementImmediately();
	Movement->SetMovementMode(RestoreMode);
	bMovementModeSaved = false;
}
