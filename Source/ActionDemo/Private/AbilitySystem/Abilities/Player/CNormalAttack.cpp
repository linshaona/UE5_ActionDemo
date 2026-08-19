// make by linshao


#include "AbilitySystem/Abilities/Player/CNormalAttack.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Character/CPlayerCharacter.h"

void UCNormalAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                     const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
                                     const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	
	ACPlayerCharacter* PlayerCharacter = Cast<ACPlayerCharacter>(ActorInfo->AvatarActor.Get());
	if (!PlayerCharacter || !CommitAbility(Handle, ActorInfo, ActivationInfo) )
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this,
		NAME_None,
		AttackMontage,
		1.0f
	);

	if (!MontageTask)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	MontageTask->OnCompleted.AddDynamic(
		this,
		&ThisClass::OnMontageCompleted
	);

	MontageTask->OnInterrupted.AddDynamic(
		this,
		&ThisClass::OnMontageInterrupted
	);

	MontageTask->OnCancelled.AddDynamic(
		this,
		&ThisClass::OnMontageCancelled
	);

	MontageTask->OnBlendOut.AddDynamic(
		this,
		&ThisClass::OnMontageBlendOut
	);

	MontageTask->ReadyForActivation();
}

UCNormalAttack::UCNormalAttack()
{
	FGameplayTagContainer Tags;
	Tags.AddTag(CTags::Input::NormalAttack);
	SetAssetTags(Tags);
}

void UCNormalAttack::OnMontageCompleted()
{
	EndAbility(
		CurrentSpecHandle,
		CurrentActorInfo,
		CurrentActivationInfo,
		true,
		false
	);
}

void UCNormalAttack::OnMontageInterrupted()
{
	EndAbility(
		CurrentSpecHandle,
		CurrentActorInfo,
		CurrentActivationInfo,
		true,
		true
	);
}

void UCNormalAttack::OnMontageCancelled()
{
	EndAbility(
		CurrentSpecHandle,
		CurrentActorInfo,
		CurrentActivationInfo,
		true,
		true
	);
}

void UCNormalAttack::OnMontageBlendOut()
{
	EndAbility(
		CurrentSpecHandle,
		CurrentActorInfo,
		CurrentActivationInfo,
		true,
		false
	);
}
