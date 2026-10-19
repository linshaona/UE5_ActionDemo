// make by linshao


#include "AbilitySystem/Abilities/Player/CJump.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Character/CBaseCharacter.h"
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

	// 起身尾段跳跃：解锁 Notify（UCNotify_KnockupRecover）已先于取消窗口触发（Knockdown 标签已清），
	// 此时停掉仍在 DefaultSlot 播放的起身蒙太奇，让跳跃姿态立即接管画面。
	// 不停的话起身蒙太奇槽位优先级高于移动状态动画——角色物理上跳了，画面却还是起身动作直到播完。
	// 安全性：此处只在标签已解锁后才可能到达；蒙太奇上的 ANS_InvincibleWindow 随 Montage_Stop
	// 正常走 NotifyEnd 摘无敌标签，不会残留
	if (ACBaseCharacter* BaseChar = Cast<ACBaseCharacter>(Char))
	{
		if (UAnimMontage* GetupMontage = BaseChar->GetActiveKnockupGetupMontage())
		{
			if (UAnimInstance* Anim = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr)
			{
				if (Anim->Montage_IsActive(GetupMontage))
				{
					Anim->Montage_Stop(0.15f, GetupMontage);
				}
			}
		}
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
