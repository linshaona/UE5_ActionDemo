// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/Enemy/CEnemyDashAttack.h"
#include "CEnemyStraightDashAttack.generated.h"

/**
 * 直线加速突进（Area2 Crunch Dashing）：无弧线、无滞空——激活瞬间锁定水平方向，
 * 切 Flying 移动模式后由推进钩子持续写速度，从 DashStartSpeed 起 按 DashAcceleration
 * 加速、封顶 DashMaxSpeed。Flying 豁免重力/地面摩擦/坡度，轨迹严格直线
 * （移动模式 save/restore 惯例同 CBaseEnemyCharacter 的 AwaitBattle 冻结，含 MOVE_None 兜底）。
 *
 * 新增退出条件【卡墙】：连续多帧实际位移远低于预期位移（撞墙推不进）即收招。
 * 新增退出条件【抵达锁点】：本类 ctor 默认启用基类锁点窗口（bLockDashTargetLocation），
 * 一次决策的多段突进冲同一快照位置；冲过该点即收招，不对着"残影"滑满 MaxDashDistance。
 * 命中/距离/超时退出与蒙太奇收招流程全部沿用基类；bExitOnLand 对贴地突进自然不触发。
 */
UCLASS()
class ACTIONDEMO_API UCEnemyStraightDashAttack : public UCEnemyDashAttack
{
	GENERATED_BODY()

public:
	UCEnemyStraightDashAttack();

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle,
	                        const FGameplayAbilityActorInfo* ActorInfo,
	                        const FGameplayAbilityActivationInfo ActivationInfo,
	                        bool bReplicateEndAbility,
	                        bool bWasCancelled) override;

protected:
	virtual bool LaunchDashMovement(ACharacter* DashCharacter, const FVector& StartLoc, const FVector& TargetLoc) override;

	virtual void UpdateDashMovement(float DeltaSeconds) override;

	virtual void HandleDashExit(const FString& Reason) override;

private:
	/** 恢复突进前的移动模式并清空突进速度（幂等：仅发起过且未恢复过时生效） */
	void RestoreMovementMode();

public:
	/** 初速 (cm/s)：突进发起瞬间的速度 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Dash", meta = (ClampMin = "0.0"))
	float DashStartSpeed = 600.f;

	/** 加速度 (cm/s²)：推进钩子里按 tick 递增速度 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Dash", meta = (ClampMin = "0.0"))
	float DashAcceleration = 2000.f;

	/** 最大速度 (cm/s)：加速封顶 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Dash", meta = (ClampMin = "0.0"))
	float DashMaxSpeed = 1800.f;

private:
	/** 突进方向（水平，激活瞬间锁定，不跟踪目标移动） */
	FVector DashDirection = FVector::ZeroVector;

	/** 当前突进速度（DashStartSpeed 起，按加速度递增封顶） */
	float CurrentDashSpeed = 0.f;

	/** 上 tick 位置（卡墙检测基准） */
	FVector LastTickLocation = FVector::ZeroVector;

	/** 连续卡墙帧计数（连续 3 帧实际位移 << 预期才退出，防单帧误判） */
	int32 BlockedTickCount = 0;

	/** 突进前的移动模式（bMovementModeSaved=false 时无效） */
	TEnumAsByte<EMovementMode> PreDashMovementMode{MOVE_Walking};

	/** 是否保存了待恢复的移动模式（幂等闸） */
	bool bMovementModeSaved = false;
};
