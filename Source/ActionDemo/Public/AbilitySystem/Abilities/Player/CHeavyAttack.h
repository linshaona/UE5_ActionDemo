// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/CBaseAbility.h"
#include "Damage/CDamageTypes.h"
#include "GameplayTagContainer.h"
#include "ActiveGameplayEffectHandle.h"
#include "CHeavyAttack.generated.h"

class UAnimMontage;
class UAbilityTask_PlayMontageAndWait;
class UAbilityTask_WaitGameplayEvent;
class UAbilityTask_WaitDelay;
class UGameplayEffect;
class UNiagaraSystem;
class USoundBase;
struct FOnAttributeChangeData;

/**
 * 蓄力重攻击技能 (高频 Periodic GE 充能 + 单蒙太奇 Section 跳转 + 独立伤害模块对接)
 *
 * 蒙太奇结构预期：
 *   [ Start ] ──► [ Loop ↺ ]
 *                    │ (松手 / 满蓄)
 *                    ├──► [ End_Normal  (未蓄满出招) ]
 *                    └──► [ End         (满蓄力出招) ]
 *
 * 机制说明：
 *  - 激活 Ability -> 施加 Infinite + Period=0.05s 的充能 GE (ChargingStateGEClass)，平滑累加 ChargeEnergy 能量。
 *  - 蓄力期间施加持续消耗体力的 GE (StaminaCostGEClass，与冲刺同款：激活时施加，出招/结束时移除)。
 *  - 监听松手 (ReleaseEventTag) 或 满蓄超时 -> 立即移除充能 GE，跳转至出招 Section (End_Normal / End)。
 *  - 挥刀扫掠 (UCBaseAttackTraceWindow) -> 触发 OnAttackHit，通过 UCCombatDamageLibrary 对接统一伤害中枢。
 *  - 出招蒙太奇完全播放完毕 (OnMontageCompleted) -> 正式 EndAbility。
 */
UCLASS()
class ACTIONDEMO_API UCHeavyAttack : public UCBaseAbility
{
	GENERATED_BODY()

public:
	UCHeavyAttack();
	void CancelFromDodge();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	// -------------------------------------------------------------
	// 蒙太奇与 Section 配置
	// -------------------------------------------------------------
	/** 统一的蓄力攻击蒙太奇 (包含 Start, Loop, End_Normal, End 各 Section) */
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
	// Motion Warping 自动转向配置
	// -------------------------------------------------------------
	/** 是否在激活技能与出招时自动更新 Motion Warping 目标 (朝向) */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|MotionWarping")
	bool bEnableCombatMotionWarping = true;

	/** 蒙太奇中配置的平移+旋转 Warp Target 标识名称 (用于突进吸附) */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|MotionWarping", meta = (EditCondition = "bEnableCombatMotionWarping"))
	FName WarpTargetName = FName("CombatTarget");

	/** 最大有效吸附距离 (锁定目标在此距离内才吸附到身前，超出则取消位移吸附保持原生 Root Motion) */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|MotionWarping", meta = (EditCondition = "bEnableCombatMotionWarping"))
	float MaxWarpDistance = 300.0f;

	/** 吸附落点停在敌人身前的偏移距离 (防止贴脸穿模) */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|MotionWarping", meta = (EditCondition = "bEnableCombatMotionWarping"))
	float WarpTargetOffsetDistance = 100.0f;

	// -------------------------------------------------------------
	// Motion Warping 参数只读访问 (DebugActor 吸附圈的唯一数据源，勿再自存一份)
	// -------------------------------------------------------------
public:
	bool IsCombatMotionWarpingEnabled() const { return bEnableCombatMotionWarping; }
	FName GetCombatWarpTargetName() const { return WarpTargetName; }
	float GetCombatMaxWarpDistance() const { return MaxWarpDistance; }
	float GetCombatWarpTargetOffset() const { return WarpTargetOffsetDistance; }

protected:
	// -------------------------------------------------------------
	// 蓄力与能量参数配置
	// -------------------------------------------------------------
	/** 蓄力期间施加的持续充能 GE (Infinite, Period=0.05s, 持续增加 ChargeEnergy) */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|Config")
	TSubclassOf<UGameplayEffect> ChargingStateGEClass;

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

	/** 蓄力期间持续消耗体力的 GameplayEffect（与冲刺同款：Infinite 周期 GE，激活时施加，出招/结束时移除） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HeavyAttack|Config")
	TSubclassOf<UGameplayEffect> StaminaCostGEClass;

	// -------------------------------------------------------------
	// 蓄力与满蓄视觉音效反馈
	// -------------------------------------------------------------
	/** 蓄力期间挂载在角色骨骼上的循环聚气特效（松手出招或被打断时自动销毁，可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HeavyAttack|VFX")
	TObjectPtr<UNiagaraSystem> ChargingLoopVFX;

	/** 满蓄力达成瞬间爆发的闪光提示特效（可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HeavyAttack|VFX")
	TObjectPtr<UNiagaraSystem> MaxChargeFlashVFX;

	/** 蓄力特效挂载骨骼/插槽名（如 hand_r；为空则挂在角色网格根部） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HeavyAttack|VFX")
	FName ChargeVFXSocketName = FName("hand_r");

	/** 蓄力期间挂载在角色上的循环音效（松手出招/打断/翻滚取消时自动淡出停止，可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HeavyAttack|SFX")
	TObjectPtr<USoundBase> ChargingLoopSound;

	/** 满蓄力达成瞬间提示音效（可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HeavyAttack|SFX")
	TObjectPtr<USoundBase> MaxChargeSound;

	// -------------------------------------------------------------
	// 伤害计算与打击预留接口
	// -------------------------------------------------------------
	/** 命中事件标签（与 UCBaseAttackTraceWindow 保持一致） */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|Hit")
	FGameplayTag HitEventTag;

	/** 命中目标时施加的基础伤害 GE 类 (统一配置使用 UCDamageExecutionCalculation 的 GE_Damage) */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|Hit")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	/** 基础动作值伤害 */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|Damage")
	float BaseDamage = 35.0f;

	/** 满蓄力释放时的伤害倍率 (例如 2.0 代表 200% 伤害) */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|Damage")
	float FullyChargedDamageMultiplier = 2.0f;

	/** 未蓄满松手时的伤害倍率 */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|Damage")
	float UnchargedDamageMultiplier = 1.2f;

	/** 破韧削韧值 */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|Damage")
	float PoiseDamage = 30.0f;

	/** 卡肉顿帧时长 (秒) */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|Damage")
	float HitStopDuration = 0.08f;

	/** 未蓄满松手释放时的受击等级（默认重硬直） */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|Damage")
	EHitReactionLevel UnchargedHitReaction = EHitReactionLevel::Heavy;

	/** 满蓄力释放时的受击等级（默认击倒/扫倒） */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|Damage")
	EHitReactionLevel FullyChargedHitReaction = EHitReactionLevel::KnockDown;

	/** 击飞强度挡位（任一阶段受击等级为 KnockUp/BlowAway 时显示，作用于触发击飞的那一击） */
	UPROPERTY(EditDefaultsOnly, Category = "HeavyAttack|Damage", meta = (EditCondition = "UnchargedHitReaction == EHitReactionLevel::KnockUp || UnchargedHitReaction == EHitReactionLevel::BlowAway || FullyChargedHitReaction == EHitReactionLevel::KnockUp || FullyChargedHitReaction == EHitReactionLevel::BlowAway", EditConditionHides))
	EKnockupTier KnockupTier = EKnockupTier::Medium;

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

	/** 监听体力属性变化的回调（蓄力期间体力耗尽 → 强制未蓄满出招，与冲刺的体力管理对齐） */
	void OnStaminaChanged(const FOnAttributeChangeData& ChangeData);

	UFUNCTION()
	void OnMontageCompleted();

	UFUNCTION()
	void OnMontageInterrupted();

	UFUNCTION()
	void OnMontageCancelled();

	UFUNCTION()
	void OnMontageBlendOut();

private:
	/** 统一触发释放动作并结算能量与伤害（松手或满蓄时调用） */
	void ReleaseAttack(bool bIsFullyCharged);

	/** 移除蓄力充能 GE */
	void RemoveChargingGE();

	/** 移除蓄力扣体力 GE（与冲刺的 CostGEHandle 移除同款） */
	void RemoveStaminaCostGE();

	/** 停止并清理蓄力聚气循环粒子与音效（预测端本地停 + 权威端广播停） */
	void ClearChargingLoopVFX(const FGameplayAbilityActorInfo* ActorInfo = nullptr, const FGameplayAbilityActivationInfo* ActivationInfo = nullptr);

	bool bHeavyChargeFXActive = false;

	float InitialEnergy = 0.0f;
	float EffectiveMaxEnergy = 100.0f;
	float EffectiveGainRate = 50.0f;
	float AbilityStartTime = 0.0f;
	bool bIsCharging = false;
	bool bCancelledByDodge = false;
	bool bLastAttackFullyCharged = false;

	/** 上一次松手瞬间的蓄力完成度 [0.0 ~ 1.0]（未蓄满出招的伤害倍率按此比例连续插值） */
	float LastReleaseChargeRatio = 0.0f;

	/** 记录激活期间施加的充能 GE Handle */
	FActiveGameplayEffectHandle ChargingGEHandle;

	/** 记录激活期间施加的扣体力 GE Handle */
	FActiveGameplayEffectHandle StaminaCostGEHandle;

	/** 蓄力期间的体力属性变化监听句柄 */
	FDelegateHandle StaminaChangedDelegateHandle;

	UPROPERTY()
	TObjectPtr<UAbilityTask_PlayMontageAndWait> MontageTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> WaitReleaseEventTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> WaitHitEventTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitDelay> MaxChargeDelayTask;
};
