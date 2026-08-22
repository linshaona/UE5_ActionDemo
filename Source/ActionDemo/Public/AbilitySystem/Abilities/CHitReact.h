// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "CBaseAbility.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "CHitReact.generated.h"

class UAbilityTask_PlayMontageAndWait;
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

	UPROPERTY(EditAnywhere,Category="Abilities")
	TObjectPtr<UAnimMontage>HitMontage;
	
	TObjectPtr<UAbilityTask_PlayMontageAndWait>MontageTask;

	TObjectPtr<UAbilityTask_WaitGameplayEvent>WaitHitEventTask;
	
	//FVector AvatarForward{};
	//FVector ToInstigator{};
	
	UFUNCTION()
	void OnGameplayEventReceived(FGameplayEventData Payload);
};
