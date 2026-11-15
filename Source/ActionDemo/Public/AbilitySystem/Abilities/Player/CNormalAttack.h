// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/CBaseAbility.h"
#include "Damage/CDamageTypes.h"
#include "CNormalAttack.generated.h"

class UAnimMontage;
class UAbilityTask_PlayMontageAndWait;
class UAbilityTask_WaitGameplayEvent;
class UGameplayEffect;

/**
 * 普攻技能基类
 */
UCLASS()
class ACTIONDEMO_API UCNormalAttack : public UCBaseAbility
{
	GENERATED_BODY()

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

public:
	UCNormalAttack();

	UPROPERTY(EditAnywhere, Category = "Montage")
	TObjectPtr<UAnimMontage> AttackMontage;

	UPROPERTY()
	TObjectPtr<UAbilityTask_PlayMontageAndWait> MontageTask;

	UPROPERTY(EditAnywhere, Category = "Montage")
	FGameplayTagContainer RemoveTag{};

	// -------------------------------------------------------------
	// Motion Warping 自动转向配置
	// -------------------------------------------------------------
	/** 是否在激活技能时自动计算并更新 Motion Warping 目标 (朝向/吸附) */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|MotionWarping")
	bool bEnableCombatMotionWarping = true;

	/** 蒙太奇中配置的平移+旋转 Warp Target 标识名称 (用于突进吸附) */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|MotionWarping", meta = (EditCondition = "bEnableCombatMotionWarping"))
	FName WarpTargetName = FName("CombatTarget");

	/** 最大有效吸附距离 (锁定目标在此距离内才吸附到身前，超出则取消位移吸附保持原生 Root Motion) */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|MotionWarping", meta = (EditCondition = "bEnableCombatMotionWarping"))
	float MaxWarpDistance = 250.0f;

	/** 吸附落点停在敌人身前的偏移距离 (防止贴脸穿模) */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|MotionWarping", meta = (EditCondition = "bEnableCombatMotionWarping"))
	float WarpTargetOffsetDistance = 100.0f;

	// -------------------------------------------------------------
	// Motion Warping 参数只读访问 (DebugActor 吸附圈的唯一数据源，勿再自存一份)
	// -------------------------------------------------------------
	bool IsCombatMotionWarpingEnabled() const { return bEnableCombatMotionWarping; }
	FName GetCombatWarpTargetName() const { return WarpTargetName; }
	float GetCombatMaxWarpDistance() const { return MaxWarpDistance; }
	float GetCombatWarpTargetOffset() const { return WarpTargetOffsetDistance; }

	// -------------------------------------------------------------
	// 伤害与打击感配置
	// -------------------------------------------------------------
	/** 命中事件标签（与 UCBaseAttackTraceWindow 保持一致） */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Hit")
	FGameplayTag HitEventTag;

	/** 命中目标时施加的基础伤害 GE 类 (统一使用配置了 UCDamageExecutionCalculation 的 GE) */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Hit")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	/** 普攻动作值基础伤害 */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Damage")
	float BaseDamage = 15.0f;

	/** 普攻削韧破防值 */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Damage")
	float PoiseDamage = 10.0f;

	/** 卡肉顿帧时长 (秒，例如 0.05s) */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Damage")
	float HitStopDuration = 0.05f;

	/** 普攻受击等级（可在蓝图按招式自由配置：轻受击/重受击/击飞等） */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Damage")
	EHitReactionLevel HitReactionLevel = EHitReactionLevel::Light;

	/** 击飞强度挡位（仅受击等级为 KnockUp/BlowAway 时显示） */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Damage", meta = (EditCondition = "HitReactionLevel == EHitReactionLevel::KnockUp || HitReactionLevel == EHitReactionLevel::BlowAway", EditConditionHides))
	EKnockupTier KnockupTier = EKnockupTier::Medium;

	/** 命中目标时的回调虚函数 (C++与蓝图均可扩展打击感、卡肉顿帧等) */
	UFUNCTION(BlueprintNativeEvent, Category = "Combat|Hit")
	void OnAttackHit(const FGameplayEventData& Payload);
	virtual void OnAttackHit_Implementation(const FGameplayEventData& Payload);

	UFUNCTION()
	void OnHitEventReceived(FGameplayEventData Payload);

	UFUNCTION()
	void OnMontageCompleted();

	UFUNCTION()
	void OnMontageInterrupted();

	UFUNCTION()
	void OnMontageCancelled();

	UFUNCTION()
	void OnMontageBlendOut();

private:
	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> WaitHitEventTask;
};
