// make by linshao

#include "AbilitySystem/Abilities/Player/CSprint.h"

#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystemComponent.h"
#include "Character/CPlayerCharacter.h"
#include "Components/CCharacterMovementComponent.h"
#include "GameplayTags/Tags.h"

UCSprint::UCSprint()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	// 设置 Ability Tags
	SetAssetTags(FGameplayTagContainer(CTags::Input::Sprint));

	// 激活期间赋予角色 Sprinting 状态标签
	ActivationOwnedTags.AddTag(CTags::Action::State::Sprinting);

	// 攻击/重攻击/波状连段/闪避/受击等状态下禁止激活冲刺
	ActivationBlockedTags.AddTag(CTags::Action::State::Attacking);
	ActivationBlockedTags.AddTag(CTags::Action::State::WaveAttacking);
	ActivationBlockedTags.AddTag(CTags::Action::State::HeavyAttacking);
	ActivationBlockedTags.AddTag(CTags::Action::State::Dodging);
}

void UCSprint::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
                               const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	ACPlayerCharacter* PlayerChar = Cast<ACPlayerCharacter>(ActorInfo->AvatarActor.Get());
	if (!PlayerChar)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UCCharacterMovementComponent* MoveComp = Cast<UCCharacterMovementComponent>(PlayerChar->GetCharacterMovement());
	if (MoveComp)
	{
		MoveComp->SetWantsToSprint(true);
	}

	// 如果配置了持续扣体力的 GE，在激活时赋予
	if (StaminaCostGEClass && ActorInfo->AbilitySystemComponent.IsValid())
	{
		FGameplayEffectContextHandle ContextHandle = ActorInfo->AbilitySystemComponent->MakeEffectContext();
		ContextHandle.AddSourceObject(this);
		FGameplayEffectSpecHandle SpecHandle = ActorInfo->AbilitySystemComponent->MakeOutgoingSpec(StaminaCostGEClass, GetAbilityLevel(), ContextHandle);
		if (SpecHandle.IsValid())
		{
			CostGEHandle = ActorInfo->AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
		}
	}

	// 创建 WaitGameplayEvent 任务监听按键松开/结束事件
	WaitInputCompleteTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this,
		CTags::Input::State::Complete,
		nullptr,
		false, // OnlyTriggerOnce = false (或者 true)
		false  // OnlyMatchExact = false
	);

	if (WaitInputCompleteTask)
	{
		WaitInputCompleteTask->EventReceived.AddDynamic(this, &UCSprint::OnSprintInputCompleted);
		WaitInputCompleteTask->ReadyForActivation();
	}
}

void UCSprint::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
                          const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (WaitInputCompleteTask)
	{
		WaitInputCompleteTask->EndTask();
		WaitInputCompleteTask = nullptr;
	}

	// 移除持续消耗体力的 GE
	if (CostGEHandle.IsValid() && ActorInfo && ActorInfo->AbilitySystemComponent.IsValid())
	{
		ActorInfo->AbilitySystemComponent->RemoveActiveGameplayEffect(CostGEHandle);
		CostGEHandle.Invalidate();
	}

	// 恢复移动组件的冲刺状态
	if (ActorInfo && ActorInfo->AvatarActor.IsValid())
	{
		if (ACPlayerCharacter* PlayerChar = Cast<ACPlayerCharacter>(ActorInfo->AvatarActor.Get()))
		{
			if (UCCharacterMovementComponent* MoveComp = Cast<UCCharacterMovementComponent>(PlayerChar->GetCharacterMovement()))
			{
				MoveComp->SetWantsToSprint(false);
			}
		}
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UCSprint::OnSprintInputCompleted(FGameplayEventData Payload)
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
