// make by linshao


#include "AbilitySystem/Abilities/Player/CWaveAttack.h"

#include "Character/CPlayerCharacter.h"
#include "Components/CCombatComponent.h"
#include "GameplayTags/Tags.h"

UCWaveAttack::UCWaveAttack()
{
	FGameplayTagContainer Tags;
	Tags.AddTag(CTags::Input::WaveAttack);
	SetAssetTags(Tags);
}

void UCWaveAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	
	ACPlayerCharacter* Character = Cast<ACPlayerCharacter>(ActorInfo->AvatarActor.Get());



	CombatComp = Character->FindComponentByClass<UCCombatComponent>();



	if(!CombatComp)
	{
		EndAbility(
		Handle,
		ActorInfo,
		ActivationInfo,
		true,
		false
		);

		return;
	}
	
}

