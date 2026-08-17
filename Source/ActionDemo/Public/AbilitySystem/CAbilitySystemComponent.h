// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"

#include "CAbilitySystemComponent.generated.h"


UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UCAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:

	UCAbilitySystemComponent();

	virtual void OnGiveAbility(FGameplayAbilitySpec& AbilitySpec) override;
	virtual void OnRep_ActivateAbilities() override;
	
	
		
private:
	
	void HandleAutoActivatedAbility(const FGameplayAbilitySpec& AbilitySpec);
};
