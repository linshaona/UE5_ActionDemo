// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/Enemy/CBaseEnemyAttack.h"
#include "Damage/CDamageTypes.h"
#include "CEnemyNormalAttack.generated.h"

class UAnimMontage;
class UAbilityTask_PlayMontageAndWait;
class UAbilityTask_WaitGameplayEvent;
class UGameplayEffect;

/**
 * 敌人基础普攻技能 (解耦玩家专属逻辑，专注于通用蒙太奇播放与伤害结算)
 * 攻击互斥（Attacking 期间拒绝再激活）由基类 UCBaseEnemyAttack 统一承担
 */
UCLASS()
class ACTIONDEMO_API UCEnemyNormalAttack : public UCBaseEnemyAttack
{
	GENERATED_BODY()

public:
	UCEnemyNormalAttack();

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
	/** 伤害命中结算（可通过蓝图重写或走默认 C++ 逻辑） */
	UFUNCTION(BlueprintNativeEvent, Category = "Combat|Hit")
	void OnAttackHit(const FGameplayEventData& Payload);
	virtual void OnAttackHit_Implementation(const FGameplayEventData& Payload);

	/** 接收来自 ANS_AttackTrace 的命中事件（virtual：派生类可在转发父类后追加收招等逻辑） */
	UFUNCTION()
	virtual void OnHitEventReceived(FGameplayEventData Payload);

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
	/** 攻击播放的蒙太奇 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Anim")
	TObjectPtr<UAnimMontage> AttackMontage;

	/** 普攻动作值基础伤害 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	float BaseDamage = 15.0f;

	/** 削韧破防值 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	float PoiseDamage = 10.0f;

	/** 攻击卡肉/顿帧时间 (秒) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	float HitStopDuration = 0.05f;

	/** 受击硬直等级 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	EHitReactionLevel HitReactionLevel = EHitReactionLevel::Light;

	/** 击飞强度挡位（仅受击等级为 KnockUp/BlowAway 时显示） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage", meta = (EditCondition = "HitReactionLevel == EHitReactionLevel::KnockUp || HitReactionLevel == EHitReactionLevel::BlowAway", EditConditionHides))
	EKnockupTier KnockupTier = EKnockupTier::Medium;

	/** 伤害结算应用的 GameplayEffect 类 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	/** 监听攻击命中的 Tag (默认 CTags::Event::Combat::Hit) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Tags")
	FGameplayTag HitEventTag;

private:
	UPROPERTY()
	TObjectPtr<UAbilityTask_PlayMontageAndWait> MontageTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> WaitHitEventTask;
};
