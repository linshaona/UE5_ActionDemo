// make by linshao


#include "AbilitySystem/Abilities/CBaseAbility.h"

#include "AIController.h"
#include "GameplayAbilities/Private/Tests/GameplayCueTests.h"
#include "Utils/UCustomDefinition.h"

UCBaseAbility::UCBaseAbility()
{	
	SetAssetTags(FGameplayTagContainer(CTags::Abilities::ActivateOnGiven));
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	ReplicationPolicy = EGameplayAbilityReplicationPolicy::ReplicateYes;
}
