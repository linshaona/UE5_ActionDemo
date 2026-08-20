// make by linshao

#include "AbilitySystem/Abilities/Player/CNormalAttack.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Character/CPlayerCharacter.h"
#include "Components/CCombatComponent.h"
#include "GameplayTags/Tags.h"

UCNormalAttack::UCNormalAttack()
{
	HitEventTag = CTags::Event::Combat::Hit;

	FGameplayTagContainer Tags;
	Tags.AddTag(CTags::Input::NormalAttack);
	SetAssetTags(Tags);
}

void UCNormalAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                     const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
                                     const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (ASC)
	{
		// 1. 自动消耗本次激活所要求的 Window 类条件 Tag (Token/Condition Consumption)
		for (const FGameplayTag& ReqTag : ActivationRequiredTags)
		{
			if (ReqTag.MatchesTag(CTags::Window::Combat) || ReqTag.MatchesTag(CTags::Window::PreInput))
			{
				if (ASC->GetTagCount(ReqTag) > 0)
				{
					ASC->RemoveLooseGameplayTag(ReqTag);
				}
			}
		}

		// 2. 进招瞬间清空预输入缓存，防止上一招残留
		if (ACPlayerCharacter* PC = Cast<ACPlayerCharacter>(ActorInfo->AvatarActor.Get()))
		{
			if (UCCombatComponent* CombatComp = PC->GetCombatComponent())
			{
				CombatComp->ClearPreInput();
			}
		}
	}

	ACPlayerCharacter* PlayerCharacter = Cast<ACPlayerCharacter>(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr);
	if (!PlayerCharacter || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 3. 监听攻击扫掠命中的 GameplayEvent (由 UCAttackTraceWindow 发送)
	WaitHitEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, HitEventTag);
	if (WaitHitEventTask)
	{
		WaitHitEventTask->EventReceived.AddDynamic(this, &ThisClass::OnHitEventReceived);
		WaitHitEventTask->ReadyForActivation();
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

void UCNormalAttack::OnHitEventReceived(FGameplayEventData Payload)
{
	OnAttackHit(Payload);
}

void UCNormalAttack::OnAttackHit_Implementation(const FGameplayEventData& Payload)
{
	// 默认处理：如果有配置 DamageEffectClass，则向命中目标施加伤害 GE
	if (DamageEffectClass)
	{
		if (UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo())
		{
			if (const AActor* TargetActor = Payload.Target.Get())
			{
				if (UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(TargetActor))
				{
					FGameplayEffectContextHandle ContextHandle = Payload.ContextHandle;
					if (!ContextHandle.IsValid())
					{
						ContextHandle = SourceASC->MakeEffectContext();
					}
					ContextHandle.AddInstigator(GetAvatarActorFromActorInfo(), GetAvatarActorFromActorInfo());

					SourceASC->ApplyGameplayEffectToTarget(
						DamageEffectClass->GetDefaultObject<UGameplayEffect>(),
						TargetASC,
						1.0f,
						ContextHandle
					);
				}
			}
		}
	}
}

void UCNormalAttack::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (WaitHitEventTask)
	{
		WaitHitEventTask->EndTask();
	}

	UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (ASC)
	{
		if (ASC->GetTagCount(CTags::Window::Combat) > 0)
		{
			ASC->RemoveLooseGameplayTag(CTags::Window::Combat);
		}

		if (!RemoveTag.IsEmpty())
		{
			ASC->RemoveLooseGameplayTags(RemoveTag);
		}
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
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
	if (ACPlayerCharacter* PC = Cast<ACPlayerCharacter>(GetAvatarActorFromActorInfo()))
	{
		if (UCCombatComponent* CombatComp = PC->GetCombatComponent())
		{
			CombatComp->ClearPreInput();
		}
	}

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
	if (ACPlayerCharacter* PC = Cast<ACPlayerCharacter>(GetAvatarActorFromActorInfo()))
	{
		if (UCCombatComponent* CombatComp = PC->GetCombatComponent())
		{
			CombatComp->ClearPreInput();
		}
	}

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
