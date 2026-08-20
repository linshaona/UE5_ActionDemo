// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/CBaseAbility.h"
#include "GameplayTagContainer.h"
#include "CHeavyAttack.generated.h"

class UAnimMontage;
class UAbilityTask_PlayMontageAndWait;
class UAbilityTask_WaitGameplayEvent;
class UAbilityTask_WaitDelay;
class UGameplayEffect;

/**
 * 蓄力重攻击技能 (单蒙太奇 Section 跳转架构)
 *
 * 蒙太奇结构预期：
 *   [ Start ] ──► [ Loop ↺ ]
 *                    │ (松手 / 满蓄)
 *                    ├─► [ End_Normal  (未蓄满出招) ]
 *                    └─► [ End_Charged (满蓄力出招) ]
 *
 * 机制说明：
 *  - 蓄力期间随时间累加 ChargeEnergy 能量，并被钳制在 [0, MaxChargeEnergy] 内。
 *  - 监听 GameplayEvent 松手事件 (ReleaseEventTag)，与 Enhanced Input 完美契合。
 *  - 未蓄满松手：跳转至 End_Normal，按蓄力比例调用 ApplyDamageModifier，清空能量。
 *  - 满蓄力释放：跳转至 End_Charged，满蓄力调用 ApplyDamageModifier，清空能量。
 */
UCLASS()
class ACTIONDEMO_API UCHeavyAttack : public UCBaseAbility
{
	GENERATED_BODY()

public:
	UCHeavyAttack();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	// -------------------------------------------------------------
	// 蒙太奇与 Section 配置
	// -------------------------------------------------------------
	/** 统一的蓄力攻击蒙太奇 (包含 Start, Loop, End_Normal, End_Charged 各 Section) */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|Montage")
	TObjectPtr<UAnimMontage> AttackMontage;

	/** 未蓄满松手时跳转的目标 Section */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|Montage")
	FName NormalEndSectionName = FName("End_Normal");

	/** 满蓄力释放时跳转的目标 Section */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|Montage")
	FName FullyChargedEndSectionName = FName("End");

	UPROPERTY(EditAnywhere, Category = "HeavyAttack|Montage")
	FGameplayTagContainer RemoveTag{};

	// -------------------------------------------------------------
	// 蓄力与能量参数配置
	// -------------------------------------------------------------
	/** 默认最大蓄力能量上限 (当 AttributeSet 未配置时作为保底) */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|Config")
	float DefaultMaxChargeEnergy = 100.0f;

	/** 默认蓄力充能速率 (点/秒，如 50点/秒 代表 2 秒蓄满) */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|Config")
	float DefaultChargeGainRate = 50.0f;

	/** 松手出招监听的 GameplayEvent 标签 */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|Config")
	FGameplayTag ReleaseEventTag;

	/** 攻击释放后用于扣除/清空能量的 GameplayEffect (未配置时自动在 C++ 中重置属性为 0) */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|Config")
	TSubclassOf<UGameplayEffect> ConsumeEnergyGEClass;

	// -------------------------------------------------------------
	// 伤害计算与打击预留接口
	// -------------------------------------------------------------
	/** 命中事件标签（与 UCAttackTraceWindow 保持一致） */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|Hit")
	FGameplayTag HitEventTag;

	/** 命中目标时施加的基础伤害 GE 类 */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|Hit")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	/**
	 * 伤害计算与修正预留虚函数 (C++ / 蓝图均可覆写)
	 * @param CurrentEnergy 释放瞬间最终积攒的能量
	 * @param MaxEnergy 最大能量上限
	 * @param ChargeRatio 蓄力完成度百分比 [0.0 ~ 1.0]
	 * @param bIsFullyCharged 是否达到满蓄力
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "HeavyAttack|Damage")
	void ApplyDamageModifier(float CurrentEnergy, float MaxEnergy, float ChargeRatio, bool bIsFullyCharged);
	virtual void ApplyDamageModifier_Implementation(float CurrentEnergy, float MaxEnergy, float ChargeRatio, bool bIsFullyCharged);

	/** 命中目标时的回调虚函数 (C++与蓝图均可扩展打击感、卡肉顿帧等) */
	UFUNCTION(BlueprintNativeEvent, Category = "HeavyAttack|Hit")
	void OnAttackHit(const FGameplayEventData& Payload);
	virtual void OnAttackHit_Implementation(const FGameplayEventData& Payload);

	UFUNCTION()
	void OnHitEventReceived(FGameplayEventData Payload);

	// -------------------------------------------------------------
	// 回调与状态
	// -------------------------------------------------------------
	UFUNCTION()
	void OnReleaseEventReceived(FGameplayEventData Payload);

	UFUNCTION()
	void OnMaxChargeReached();

	UFUNCTION()
	void OnMontageCompleted();

	UFUNCTION()
	void OnMontageInterrupted();

	UFUNCTION()
	void OnMontageCancelled();

	UFUNCTION()
	void OnMontageBlendOut();

private:
	/** 统一触发释放动作并结算能量与伤害 */
	void ReleaseAttack(bool bIsFullyCharged);

	float InitialEnergy = 0.0f;
	float EffectiveMaxEnergy = 100.0f;
	float EffectiveGainRate = 50.0f;
	float AbilityStartTime = 0.0f;
	bool bHasReleased = false;

	UPROPERTY()
	TObjectPtr<UAbilityTask_PlayMontageAndWait> MontageTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> WaitReleaseEventTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> WaitHitEventTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitDelay> MaxChargeDelayTask;
};
