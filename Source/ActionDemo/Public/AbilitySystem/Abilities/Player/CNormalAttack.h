// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/CBaseAbility.h"
#include "CNormalAttack.generated.h"

class UAnimMontage;
class UAbilityTask_PlayMontageAndWait;
class UAbilityTask_WaitGameplayEvent;
class UGameplayEffect;

/**
 *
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

	/** 命中事件标签（与 UCAttackTraceWindow 保持一致） */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Hit")
	FGameplayTag HitEventTag;

	/** 命中目标时施加的基础伤害 GE 类 */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Hit")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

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
