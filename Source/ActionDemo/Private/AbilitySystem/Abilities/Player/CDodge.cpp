// make by linshao


#include "AbilitySystem/Abilities/Player/CDodge.h"

#include "MotionWarpingComponent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Character/CPlayerCharacter.h"
#include "GameplayTags/Tags.h"
#include "Net/UnrealNetwork.h"
#include "Utils/CGameFunctionLibrary.h"
#include "Utils/UCustomDefinition.h"

UCDodge::UCDodge()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	SetAssetTags(FGameplayTagContainer(CTags::Input::Dodge));

	// 闪避激活期间赋予角色 Dodging 状态标签
	ActivationOwnedTags.AddTag(CTags::Action::State::Dodging);

	// 闪避激活时打断当前进行中的各类攻击与冲刺
	CancelAbilitiesWithTag.AddTag(CTags::Action::State::Attacking);
	CancelAbilitiesWithTag.AddTag(CTags::Action::State::WaveAttacking);
	CancelAbilitiesWithTag.AddTag(CTags::Action::State::HeavyAttacking);
	CancelAbilitiesWithTag.AddTag(CTags::Action::State::Sprinting);
}


void UCDodge::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	UE_LOG(LogTemp,Display,TEXT("Dodge ability is call"));
	ACPlayerCharacter* PlayerCharacter = Cast<ACPlayerCharacter>(ActorInfo->AvatarActor.Get());
	if (!PlayerCharacter || !CommitAbility(Handle, ActorInfo, ActivationInfo) || !DodgeMontage)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	//通过获取加速度
	const float DirectionDeg = UCGameFunctionLibrary::GetForwardDirection(PlayerCharacter);
	const ECustomDirection DodgeDirection = UCGameFunctionLibrary::GetDirection(DirectionDeg);
	const FName DodgeSectionName = UCGameFunctionLibrary::GetDirectionName(DodgeDirection);

	MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this,
		NAME_None,
		DodgeMontage,
		PlayRate,
		DodgeSectionName
	);

	if (!MontageTask)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	MontageTask->OnCompleted.AddDynamic(
		this,
		&UCDodge::OnMontageCompleted
	);

	MontageTask->OnInterrupted.AddDynamic(
		this,
		&UCDodge::OnMontageInterrupted
	);

	MontageTask->OnCancelled.AddDynamic(
		this,
		&UCDodge::OnMontageCancelled
	);

	MontageTask->OnBlendOut.AddDynamic(
		this,
		&UCDodge::OnMontageBlendOut
	);

	MontageTask->ReadyForActivation();
}

void UCDodge::OnMontageCompleted()
{
	EndAbility(
		CurrentSpecHandle,
		CurrentActorInfo,
		CurrentActivationInfo,
		true,
		false
	);
}

void UCDodge::OnMontageInterrupted()
{
	EndAbility(
		CurrentSpecHandle,
		CurrentActorInfo,
		CurrentActivationInfo,
		true,
		true
	);
}

void UCDodge::OnMontageCancelled()
{
	EndAbility(
		CurrentSpecHandle,
		CurrentActorInfo,
		CurrentActivationInfo,
		true,
		true
	);
}

void UCDodge::OnMontageBlendOut()
{
	EndAbility(
		CurrentSpecHandle,
		CurrentActorInfo,
		CurrentActivationInfo,
		true,
		false
	);
}
