// make by linshao


#include "AbilitySystem/CAbilitySystemComponent.h"

#include "GameplayTags/Tags.h"
#include "Utils/UCustomDefinition.h"

// Sets default values for this component's properties
UCAbilitySystemComponent::UCAbilitySystemComponent()
{

	PrimaryComponentTick.bCanEverTick = true;

	
}

void UCAbilitySystemComponent::OnGiveAbility(FGameplayAbilitySpec& AbilitySpec)
{
	Super::OnGiveAbility(AbilitySpec);

	HandleAutoActivatedAbility(AbilitySpec);
}

void UCAbilitySystemComponent::OnRep_ActivateAbilities()
{
	Super::OnRep_ActivateAbilities();

	for (const FGameplayAbilitySpec& AbilitySpec : ActivatableAbilities.Items)
	{
		HandleAutoActivatedAbility(AbilitySpec);
	}
}

void UCAbilitySystemComponent::HandleAutoActivatedAbility(const FGameplayAbilitySpec& AbilitySpec)
{
	if (!IsValid(AbilitySpec.Ability)) return;
	
	for (const FGameplayTag Tag:AbilitySpec.Ability->GetAssetTags())
	{
		if (Tag.MatchesTagExact(CTags::Abilities::ActivateOnGiven))
		{
			TryActivateAbility(AbilitySpec.Handle);
			return;  
		}
	}
}



