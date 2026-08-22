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
	// Motion Warping 自动吸附与转向配置
	// -------------------------------------------------------------
	/** 是否在激活技能时自动计算并更新 Motion Warping 目标 (朝向/吸附) */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|MotionWarping")
	bool bEnableCombatMotionWarping = true;

	/** 是否允许在锁定状态下开启突进位移吸附 (第一招勾选开启突进位移，后续连招不勾选仅转向) */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|MotionWarping", meta = (EditCondition = "bEnableCombatMotionWarping"))
	bool bEnableTranslationWarp = false;

	/** 蒙太奇中配置的 Warp Target 标识名称 */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|MotionWarping", meta = (EditCondition = "bEnableCombatMotionWarping"))
	FName WarpTargetName = FName("CombatTarget");

	/** 最大吸附拉伸距离 (超出该距离不进行位移吸附，只根据输入旋转) */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|MotionWarping", meta = (EditCondition = "bEnableCombatMotionWarping"))
	float MaxWarpDistance = 500.0f;

	/** 距离敌人身前的停止偏移 (防止模型贴脸穿模) */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|MotionWarping", meta = (EditCondition = "bEnableCombatMotionWarping"))
	float TargetOffsetDistance = 120.0f;

	// -------------------------------------------------------------
	// 伤害与打击感配置
	// -------------------------------------------------------------
	/** 命中事件标签（与 UCAttackTraceWindow 保持一致） */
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
