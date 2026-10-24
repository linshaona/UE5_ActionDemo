// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/Enemy/CEnemyDashAttack.h"
#include "CEnemyLeapSlamAttack.generated.h"

class UCharacterMovementComponent;

/**
 * 跳砸突进（Area1 Boris DistantATK_P2）：两段式位移——
 * 前段开口向下抛物线（真重力 Launch），顶点拦截（竖直速度过零）后 XY 覆写清零、
 * 笔直加速下坠，落地由基类"空中->地面"跳变退出收招，落地伤害走蒙太奇 hit 通知管线。
 * 落点=顶点 XY=发动瞬间目标位置（预判锁定，目标跑开则砸空，由落地/超时兜底）。
 *
 * 【蒙太奇同步模式】bSyncToMontage=true（默认）：抛物线时间轴由 AttackMontage 长度×
 * 比例锚点驱动，起跳/顶点/落地与动画逐帧同拍（动画起跳须在第 0 帧）——
 * - 爬升段时长 = ApexTimeRatio×蒙太奇长度，世界跳升高度 = ApexHeight：
 *   定时长×定高度反解重力 g=2h/t² 与初速 Vz=g·t（临时改 GravityScale，退出/结束恢复）；
 * - 下砸段时长 = (LandTimeRatio-ApexTimeRatio)×蒙太奇长度：顶点清零速度纯重力砸地，
 *   重力同样按 h=½g·tf² 反解（下砸段重力与爬升段独立解算）；
 * - 水平速度 = 水平位移/爬升时长，到顶瞬间恰在目标头顶。
 * 关闭同步模式 = 纯物理参数模式：ApexHeight 定高度（Vz=√(2gh) 自然到顶），
 * PlungeSpeed 定下砸初速，重力不改动——时长由物理自然决定，不保证与动画对拍。
 */
UCLASS()
class ACTIONDEMO_API UCEnemyLeapSlamAttack : public UCEnemyDashAttack
{
	GENERATED_BODY()

public:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	                             const FGameplayAbilityActorInfo* ActorInfo,
	                             const FGameplayAbilityActivationInfo ActivationInfo,
	                             const FGameplayEventData* TriggerEventData) override;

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
	/** 临时改 GravityScale 到目标重力加速度 (cm/s²)；首次改动前记录原值供恢复 */
	void SetScaledGravity(UCharacterMovementComponent* Movement, float TargetGravityAccel);

	/** 恢复突进前的 GravityScale（幂等） */
	void RestoreGravity();

public:
	/** 蒙太奇同步模式：弹道时间轴由 AttackMontage 长度×比例锚点驱动（动画起跳须在第 0 帧） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Dash")
	bool bSyncToMontage = true;

	/** 蒙太奇长度比例：动画到达最高点的时刻（AM_DistantATK_P2 第 24/70 帧 @30fps） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Dash", meta = (ClampMin = "0.05", ClampMax = "0.95", EditCondition = "bSyncToMontage"))
	float ApexTimeRatio = 0.343f;

	/** 蒙太奇长度比例：动画砸到地面的时刻（AM_DistantATK_P2 第 40/70 帧 @30fps） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Dash", meta = (ClampMin = "0.1", ClampMax = "1.0", EditCondition = "bSyncToMontage"))
	float LandTimeRatio = 0.571f;

	/** 抛物线顶点相对出发点的高度 (cm)：同步模式=世界跳升幅度（对齐动画观感）；非同步模式=解算输入 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Dash", meta = (ClampMin = "1.0"))
	float ApexHeight = 500.f;

	/** 下砸初速 (cm/s)，仅非同步模式使用（同步模式按落地时刻反解重力纯加速砸地） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Dash", meta = (ClampMin = "0.0"))
	float PlungeSpeed = 1200.f;

	/** 顶点拦截时跳转的蒙太奇 section（下砸姿态段）；None=不跳 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Dash")
	FName PlungeSection = NAME_None;

private:
	/** 本次激活是否已进入下砸段（幂等闸，防 30Hz 轮询重复触发拦截） */
	bool bPlunged = false;

	/** 本次激活是否走蒙太奇同步解算（蒙太奇缺失/关闭开关时回落纯物理） */
	bool bUsingSync = false;

	/** 同步模式解算缓存：爬升时长 (秒) */
	float SyncTimeToApex = 0.f;

	/** 同步模式解算缓存：下砸时长 (秒) */
	float SyncTimeToFall = 0.f;

	/** 突进前的 GravityScale（bGravityModified=false 时无效） */
	float SavedGravityScale = 1.f;

	/** 是否临时改过 GravityScale（恢复幂等闸） */
	bool bGravityModified = false;
};
