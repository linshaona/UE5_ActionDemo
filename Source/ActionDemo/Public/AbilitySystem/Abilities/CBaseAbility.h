// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "CBaseAbility.generated.h"

/**
 * 
 */
UCLASS()
class ACTIONDEMO_API UCBaseAbility : public UGameplayAbility
{
	GENERATED_BODY()
	
protected:
	UCBaseAbility();

	// 死亡硬闸：Status.Dead 期间一律禁止激活，蓝图覆写 ActivationBlockedTags 也无法绕过
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
};
