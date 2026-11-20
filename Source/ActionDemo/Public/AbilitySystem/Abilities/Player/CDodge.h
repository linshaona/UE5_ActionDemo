// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/CBaseAbility.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "CDodge.generated.h"

class UAbilityTask_PlayMontageAndWait;
/**
 *
 */
UCLASS()
class ACTIONDEMO_API UCDodge : public UCBaseAbility
{
	GENERATED_BODY()

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void CommitExecute(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

public:
	UCDodge();

	UPROPERTY(EditAnywhere, Category = "Montage")
	TObjectPtr<UAnimMontage> DodgeMontage;

	/** 完美闪避触发时对自身应用的 GameplayEffect (例如恢复耐力/能量/赋予无敌与攻击Buff等，自动复制至客户端) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effects")
	TSubclassOf<UGameplayEffect> PerfectDodgeEffectClass;

	UPROPERTY(EditAnywhere, Category = "Montage")
	float PlayRate{1.3f};

	UPROPERTY()
	TObjectPtr<UAbilityTask_PlayMontageAndWait> MontageTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> WaitEventTask;

	/** 当前闪避方向对应的 Section 名字（例如 Forward, Backward, Left, Right），完美闪避复用 */
	FName CurrentDodgeSectionName;

	/** 本次闪避是否已触发完美闪避，避免单次闪避被多次攻击重复打断触发 */
	bool bHasTriggeredPerfectDodge{false};

	UFUNCTION()
	void OnMontageCompleted();

	UFUNCTION()
	void OnMontageInterrupted();

	UFUNCTION()
	void OnMontageCancelled();

	UFUNCTION()
	void OnMontageBlendOut();

	/** 完美闪避事件回调 */
	UFUNCTION()
	void OnPerfectDodgeTriggered(FGameplayEventData Payload);
};
