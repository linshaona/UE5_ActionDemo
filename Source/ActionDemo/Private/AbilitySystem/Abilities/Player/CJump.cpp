// make by linshao


#include "AbilitySystem/Abilities/Player/CJump.h"

#include "Character/CPlayerCharacter.h"
#include "GameplayTags/Tags.h"

UCJump::UCJump()
{
	FGameplayTagContainer Tags;
	Tags.AddTag(CTags::Input::Jump);
	Tags.AddTag(CTags::Action::State::Falling);
	SetAssetTags(Tags);

	// 攻击/重攻击/波状连段攻击中禁止跳跃
	ActivationBlockedTags.AddTag(CTags::Action::State::Attacking);
	ActivationBlockedTags.AddTag(CTags::Action::State::WaveAttacking);
	ActivationBlockedTags.AddTag(CTags::Action::State::HeavyAttacking);
}

void UCJump::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
                             const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	ACPlayerCharacter* Char = Cast<ACPlayerCharacter>(ActorInfo->AvatarActor.Get());
	if (!Char || !Char->CanJump())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true); // 无法跳跃，直接失败结束
		return;
	}

	Char->Jump();

	// 绑定Character的LandedDelegate，落地时结束Ability
	Char->LandedDelegate.AddDynamic(this, &ThisClass::OnLanded);
}

void UCJump::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// 无论正常落地还是被取消，结束时统一清理 LandedDelegate 绑定
	if (ACPlayerCharacter* Char = Cast<ACPlayerCharacter>(GetAvatarActorFromActorInfo()))
	{
		Char->LandedDelegate.RemoveDynamic(this, &ThisClass::OnLanded);
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UCJump::OnLanded(const FHitResult& Hit)
{
	EndAbility(GetCurrentAbilitySpecHandle(), CurrentActorInfo,
		CurrentActivationInfo, true, false);
}
