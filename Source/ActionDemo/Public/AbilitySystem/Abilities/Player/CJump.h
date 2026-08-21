// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/CBaseAbility.h"
#include "CJump.generated.h"

/**
 * 
 */
UCLASS()
class ACTIONDEMO_API UCJump : public UCBaseAbility
{
	GENERATED_BODY()
public:

	UCJump();
protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	
	UFUNCTION()
	void OnLanded(const FHitResult& Hit);
};
