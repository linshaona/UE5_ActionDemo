// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/CBaseAbility.h"
#include "Damage/CDamageTypes.h"
#include "CShockwaveGA.generated.h"

class UAnimMontage;
class UAbilityTask_PlayMontageAndWait;
class UAbilityTask_WaitGameplayEvent;
class UGameplayEffect;
class UNiagaraSystem;
class UCameraShakeBase;

/**
 * 爆炸波 GA（玩家技能：从脚下生成按"初速+加速度"扩散的地面环形波）
 *
 * 生成链路与剑气（UCWaveAttack → ACSwrdWaveActor）完全同款：
 * 激活 → 播蒙太奇 → 监听生成帧事件（蒙太奇内 Send Gameplay Event 打
 * CTags::Event::Combat::Shockwave）→ 服务端 SpawnActor(ACShockwaveActor) + 参数注入
 * → 蒙太奇结束 EndAbility（波实体独立存在，继续扩散结算）。
 *
 * 注意：LocalPredicted 下 notify 双端 fire、事件双端到达，生成以 HasAuthority 收口——
 * 客户端表现来自波实体复制（CurrentRadius OnRep），不会本地重复生成。
 */
UCLASS()
class ACTIONDEMO_API UCShockwaveGA : public UCBaseAbility
{
	GENERATED_BODY()

public:
	UCShockwaveGA();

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
	/** 接收蒙太奇生成帧事件（仅扳机，参数全部来自 GA 配置） */
	UFUNCTION()
	void OnSpawnShockwaveEventReceived(FGameplayEventData Payload);

	/** 服务端生成波实体并注入参数，随后震屏 */
	void SpawnShockwave();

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
	/** 播放的技能蒙太奇（生成帧上放 Send Gameplay Event，EventTag = SpawnEventTag） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Anim")
	TObjectPtr<UAnimMontage> AttackMontage;

	/** 蒙太奇生成帧事件 Tag（默认 CTags::Event::Combat::Shockwave） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Tags")
	FGameplayTag SpawnEventTag;

	// ---- 伤害参数（与 UCEnemyNormalAttack / UCSecondaryBlast 对齐）----

	/** 动作值基础伤害 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	float BaseDamage = 25.0f;

	/** 削韧破防值 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	float PoiseDamage = 20.0f;

	/** 攻击卡肉/顿帧时间 (秒) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	float HitStopDuration = 0.05f;

	/** 受击硬直等级（击飞类位移由伤害库挡位体系承担） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	EHitReactionLevel HitReactionLevel = EHitReactionLevel::KnockUp;

	/** 击飞强度挡位（内圈满挡，随波前距离降档衰减） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	EKnockupTier KnockupTier = EKnockupTier::Large;

	/** 伤害结算应用的 GameplayEffect 类 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	// ---- 波扩散参数 ----

	/** 波起始半径（中心目标在首帧环带内即被命中） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Shockwave", meta = (ClampMin = "0.0"))
	float WaveInitialRadius = 50.0f;

	/** 波前初速 (cm/s) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Shockwave", meta = (ClampMin = "1.0"))
	float WaveInitialSpeed = 1200.0f;

	/** 波前加速度 (cm/s²) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Shockwave")
	float WaveAcceleration = 3000.0f;

	/** 波前速度上限 (cm/s，<=0 不封顶) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Shockwave")
	float WaveMaxSpeed = 3500.0f;

	/** 最大扩散半径（到达即消散） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Shockwave", meta = (ClampMin = "1.0"))
	float WaveMaxRadius = 900.0f;

	/** 地面环半高：目标相对波心 |ΔZ| 超出则免伤（跳太高躲过波头） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Shockwave", meta = (ClampMin = "1.0"))
	float WaveHalfHeight = 200.0f;

	/** 是否按水平距离对击飞挡位降档（超过 FullTierRadius 降一档） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Shockwave")
	bool bDowngradeTierByDistance = true;

	/** 满挡半径（水平距离超过则击飞挡位降一档） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Shockwave", meta = (EditCondition = "bDowngradeTierByDistance", EditConditionHides))
	float FullTierRadius = 250.0f;

	/** Debug 开关：绘制波环/命中点调试（调判定时开，正式关） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Shockwave")
	bool bDrawDebug = true;

	// ---- 波表现 ----

	/** 波环 Niagara 特效（NS 内可建 User.WaveRadius 浮点参数驱动环半径） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Shockwave")
	TObjectPtr<UNiagaraSystem> WaveFX = nullptr;

	/** 震屏：波生成瞬间播放的相机震动类（空则不震屏） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Shockwave")
	TSubclassOf<UCameraShakeBase> CameraShakeClass;

	/** 相机震动强度 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Shockwave", meta = (ClampMin = "0.0"))
	float CameraShakeScale = 1.0f;

private:
	UPROPERTY()
	TObjectPtr<UAbilityTask_PlayMontageAndWait> MontageTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> WaitSpawnTask;
};
