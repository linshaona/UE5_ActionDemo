// make by linshao

#include "AbilitySystem/Abilities/Enemy/CEnemyLeapSlamAttack.h"

#include "Animation/AnimMontage.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

void UCEnemyLeapSlamAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                            const FGameplayAbilityActorInfo* ActorInfo,
                                            const FGameplayAbilityActivationInfo ActivationInfo,
                                            const FGameplayEventData* TriggerEventData)
{
	// 每次激活重置下砸段状态（基类在 EndAbility 也复位，此处双保险）
	bPlunged = false;
	bUsingSync = false;
	SyncTimeToApex = 0.f;
	SyncTimeToFall = 0.f;

	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
}

bool UCEnemyLeapSlamAttack::LaunchDashMovement(ACharacter* DashCharacter, const FVector& StartLoc, const FVector& TargetLoc)
{
	UCharacterMovementComponent* Movement = DashCharacter ? DashCharacter->GetCharacterMovement() : nullptr;
	if (!Movement)
	{
		return false;
	}

	FVector LaunchVelocity = FVector::ZeroVector;

	if (bSyncToMontage && AttackMontage)
	{
		// ---- 蒙太奇同步模式：时间轴由动画锚点驱动（起跳=蒙太奇第 0 帧，与 GA 激活同帧）----
		const float MontageLength = AttackMontage->GetPlayLength();
		if (MontageLength > 0.f)
		{
			bUsingSync = true;
			SyncTimeToApex = FMath::Max(FMath::Clamp(ApexTimeRatio, 0.05f, 0.95f) * MontageLength, 0.1f);
			const float TimeToLand = FMath::Clamp(LandTimeRatio, ApexTimeRatio + 0.05f, 1.f) * MontageLength;
			SyncTimeToFall = FMath::Max(TimeToLand - SyncTimeToApex, 0.1f);

			// 爬升段：定时长×定高度反解重力与初速（h=½g·t² → g=2h/t²，Vz=g·t）
			const float AscentGravity = 2.f * ApexHeight / (SyncTimeToApex * SyncTimeToApex);
			SetScaledGravity(Movement, AscentGravity);

			LaunchVelocity = FVector(TargetLoc - StartLoc);
			LaunchVelocity.Z = 0.f;
			LaunchVelocity /= SyncTimeToApex;
			LaunchVelocity.Z = AscentGravity * SyncTimeToApex;
		}
	}

	if (!bUsingSync)
	{
		// ---- 纯物理模式：高度定初速（Vz=√(2gh)），到顶时间由物理自然决定 ----
		const float Gravity = FMath::Abs(Movement->GetGravityZ());
		if (Gravity <= 0.f)
		{
			return false;
		}
		const float LaunchZ = FMath::Sqrt(2.f * Gravity * ApexHeight);
		const float TimeToApex = LaunchZ / Gravity;
		LaunchVelocity = FVector(TargetLoc - StartLoc);
		LaunchVelocity.Z = 0.f;
		LaunchVelocity /= TimeToApex;
		LaunchVelocity.Z = LaunchZ;
	}

	DashCharacter->LaunchCharacter(LaunchVelocity, true, true);
	return true;
}

void UCEnemyLeapSlamAttack::UpdateDashMovement(float DeltaSeconds)
{
	if (bPlunged)
	{
		return;
	}

	ACharacter* DashCharacter = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	UCharacterMovementComponent* Movement = DashCharacter ? DashCharacter->GetCharacterMovement() : nullptr;
	if (!Movement)
	{
		return;
	}

	// 顶点拦截：竖直速度过零（<=0 容过零帧）即转下砸——XY 覆写清零锁死水平位置（笔直向下）
	if (Movement->IsFalling() && Movement->Velocity.Z <= 0.f)
	{
		bPlunged = true;

		if (bUsingSync)
		{
			// 下砸段：从顶点近似静止按 h=½g·tf² 反解重力纯加速砸地，落地时刻与动画对拍。
			// 注意不能走 LaunchCharacter 清零——CMC 的 PendingLaunchVelocity 以零向量为
			// "无待处理发射"哨兵，全零覆写会被静默吞掉（实测 XY 速度原样保留），
			// 直接写 Velocity 才能真正清零（同 StraightDash 每帧写速度的既有模式）
			SetScaledGravity(Movement, 2.f * ApexHeight / (SyncTimeToFall * SyncTimeToFall));
			Movement->Velocity = FVector::ZeroVector;
		}
		else
		{
			DashCharacter->LaunchCharacter(FVector(0.f, 0.f, -PlungeSpeed), true, true);
		}

		if (PlungeSection != NAME_None)
		{
			MontageJumpToSection(PlungeSection);
		}
	}
}

void UCEnemyLeapSlamAttack::HandleDashExit(const FString& Reason)
{
	Super::HandleDashExit(Reason);

	// 收招即恢复重力：下砸落地后 GravityScale 残留会让角色日常跳跃/击飞变重
	RestoreGravity();
}

void UCEnemyLeapSlamAttack::EndAbility(const FGameplayAbilitySpecHandle Handle,
                                      const FGameplayAbilityActorInfo* ActorInfo,
                                      const FGameplayAbilityActivationInfo ActivationInfo,
                                      bool bReplicateEndAbility,
                                      bool bWasCancelled)
{
	// 被打断（HitReact/Dead 取消）时 HandleDashExit 可能没走到，此处兜底恢复
	RestoreGravity();

	bPlunged = false;
	bUsingSync = false;
	SyncTimeToApex = 0.f;
	SyncTimeToFall = 0.f;

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UCEnemyLeapSlamAttack::SetScaledGravity(UCharacterMovementComponent* Movement, float TargetGravityAccel)
{
	if (!Movement)
	{
		return;
	}

	// 世界重力加速度（去掉 GravityScale 的影响——GetGravityZ 返回的是 世界重力×GravityScale）
	const float GravityScale = FMath::Max(Movement->GravityScale, 0.01f);
	const float WorldGravity = FMath::Abs(Movement->GetGravityZ()) / GravityScale;
	if (WorldGravity <= 0.f)
	{
		return;
	}

	if (!bGravityModified)
	{
		SavedGravityScale = Movement->GravityScale;
		bGravityModified = true;
	}
	Movement->GravityScale = FMath::Max(TargetGravityAccel / WorldGravity, 0.05f);
}

void UCEnemyLeapSlamAttack::RestoreGravity()
{
	ACharacter* DashCharacter = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	UCharacterMovementComponent* Movement = DashCharacter ? DashCharacter->GetCharacterMovement() : nullptr;
	if (!Movement || !bGravityModified)
	{
		return;
	}

	Movement->GravityScale = SavedGravityScale;
	bGravityModified = false;
}
