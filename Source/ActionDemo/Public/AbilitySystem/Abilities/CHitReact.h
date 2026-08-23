// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "CBaseAbility.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "CHitReact.generated.h"

/**
 *
 */
UCLASS()
class ACTIONDEMO_API UCHitReact : public UCBaseAbility
{
	GENERATED_BODY()


public:
	UCHitReact();

	UFUNCTION(BlueprintCallable,Category="Abilities")
	void CacheHitDirectionVectors(const AActor* Instigator);

	UPROPERTY(BlueprintReadOnly,Category="Abilities")
	FVector AvatarForward;

	UPROPERTY(BlueprintReadOnly,Category="Abilities")
	FVector ToInstigator;

	FName HitDirectionName{};

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	TObjectPtr<UAbilityTask_WaitGameplayEvent> WaitHitEventTask;

	UFUNCTION()
	void OnGameplayEventReceived(FGameplayEventData Payload);
};
