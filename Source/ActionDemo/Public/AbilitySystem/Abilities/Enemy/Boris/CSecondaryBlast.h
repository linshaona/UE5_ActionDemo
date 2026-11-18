// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/Enemy/CBaseEnemyAttack.h"
#include "Damage/CDamageTypes.h"
#include "CSecondaryBlast.generated.h"

class UAnimMontage;
class UAbilityTask_PlayMontageAndWait;
class UAbilityTask_WaitGameplayEvent;
class UGameplayEffect;
class UCameraShakeBase;

/**
 * Boss 爆发技（径向击退 AOE）：GASBase GA_Secondary 的 C++ 化，走 ActionDemo 统一伤害管线
 *
 * 流程：Commit → 播放爆发蒙太奇 → 蒙太奇冲击帧上的 AN_SendEventToActor 发出 BlastEventTag →
 * 爆点径向球形 Overlap 收集目标 → 逐目标交 UCCombatDamageLibrary::ApplyDamageEffect 统一结算：
 * 击飞类等级（KnockUp/BlowAway）的径向位移由伤害库自带击飞分支承担（爆点即 SourceActor，
 * 攻击者→受击者方向天然径向，且走技能锁/起身蒙太奇/击飞 Cue 完整管线），并按爆点距离分区：
 * 内圈(0~InnerRadius)按配置等级满挡击飞，外圈(InnerRadius~OuterRadius)降级 Heavy 不击飞，
 * OuterRadius 外不命中；非击飞类等级先经 ApplyRadialKnockback 做带衰减的径向推动，伤害库端不再产生位移。
 */
UCLASS()
class ACTIONDEMO_API UCSecondaryBlast : public UCBaseEnemyAttack
{
	GENERATED_BODY()

public:
	UCSecondaryBlast();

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
	/** 接收蒙太奇冲击帧事件 */
	UFUNCTION()
	void OnBlastEventReceived(FGameplayEventData Payload);

	/** 爆发结算（可通过蓝图重写定制范围/衰减规则） */
	UFUNCTION(BlueprintNativeEvent, Category = "Combat|Blast")
	void OnBlast(const FGameplayEventData& Payload);
	virtual void OnBlast_Implementation(const FGameplayEventData& Payload);

	// 蒙太奇状态回调
	UFUNCTION()
	void OnMontageCompleted();

	UFUNCTION()
	void OnMontageInterrupted();

	UFUNCTION()
	void OnMontageCancelled();

	UFUNCTION()
	void OnMontageBlendOut();

public:
	/** 爆发前播放的蒙太奇（冲击帧内嵌 AN_SendEventToActor 发出 BlastEventTag） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Anim")
	TObjectPtr<UAnimMontage> AttackMontage;

	/** 监听爆发时机的 Tag (默认 CTags::Event::Combat::Blast) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Tags")
	FGameplayTag BlastEventTag;

	// ---- 伤害参数（与 UCEnemyNormalAttack 对齐）----

	/** 动作值基础伤害 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	float BaseDamage = 30.0f;

	/** 削韧破防值 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	float PoiseDamage = 20.0f;

	/** 攻击卡肉/顿帧时间 (秒) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	float HitStopDuration = 0.05f;

	/** 受击硬直等级（KnockUp/BlowAway 时径向位移由伤害库挡位体系承担） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	EHitReactionLevel HitReactionLevel = EHitReactionLevel::KnockUp;

	/** 击飞强度挡位（内圈 0~InnerRadius 满挡；外圈降级 Heavy 不产生击飞，挡位不参与） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	EKnockupTier KnockupTier = EKnockupTier::Large;

	/** 伤害结算应用的 GameplayEffect 类 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	// ---- 径向范围与衰减 ----

	/** 击飞/满推力分界半径：0~InnerRadius 按配置等级结算（击飞类满挡），超出降级 Heavy */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Blast", meta = (ClampMin = "0.0"))
	float InnerRadius = 250.0f;

	/** 爆发判定半径：超出不命中；击飞类配置时 InnerRadius~OuterRadius 降级 Heavy，非击飞类为推力线性衰减外界 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Blast", meta = (ClampMin = "1.0"))
	float OuterRadius = 600.0f;

	/** 径向推动力度（仅非击飞类受击等级生效，击飞类位移走伤害库挡位体系） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Blast", meta = (ClampMin = "0.0"))
	float LaunchForceMagnitude = 900.0f;

	/** 推力上仰角（度）：径向方向上抬制造抛物线击退 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Blast", meta = (ClampMin = "0.0", ClampMax = "89.0"))
	float RotationAngle = 45.0f;

	// ---- 震屏 ----

	/** 爆发瞬间播放的相机震动类（空则不震屏；经 PlayerCameraManager 各端本地执行） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Blast")
	TSubclassOf<UCameraShakeBase> CameraShakeClass;

	/** 相机震动强度 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Blast", meta = (ClampMin = "0.0"))
	float CameraShakeScale = 1.0f;

	/** 相机震动生效外径（cm，<=0 表示全图无衰减，>0 时仅范围内玩家受震） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Blast", meta = (ClampMin = "0.0"))
	float CameraShakeOuterRadius = 2200.0f;

private:
	UPROPERTY()
	TObjectPtr<UAbilityTask_PlayMontageAndWait> MontageTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> WaitBlastEventTask;
};
