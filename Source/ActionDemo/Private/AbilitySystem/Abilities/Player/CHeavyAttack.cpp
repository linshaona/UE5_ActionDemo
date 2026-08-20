// make by linshao

#include "AbilitySystem/Abilities/Player/CHeavyAttack.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystem/CPlayerAttributeSet.h"
#include "Character/CPlayerCharacter.h"
#include "Components/CCombatComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTags/Tags.h"

UCHeavyAttack::UCHeavyAttack()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	ReplicationPolicy = EGameplayAbilityReplicationPolicy::ReplicateYes;

	ReleaseEventTag = CTags::Input::State::Complete;
	HitEventTag = CTags::Event::Combat::Hit;

	FGameplayTagContainer Tags;
	Tags.AddTag(CTags::Input::HeavyAttack);
	SetAssetTags(Tags);
}

void UCHeavyAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                    const FGameplayAbilityActorInfo* ActorInfo,
                                    const FGameplayAbilityActivationInfo ActivationInfo,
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

		// 2. 进招清空预输入缓存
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

	// 消除起手蓄力瞬间由于玩家先前跑动残留的速度，防止蓄力 loop 发生滑行
	if (UCharacterMovementComponent* CMC = PlayerCharacter->GetCharacterMovement())
	{
		CMC->StopMovementImmediately();
	}

	bHasReleased = false;
	AbilityStartTime = GetWorld()->GetTimeSeconds();

	// 3. 读取属性集配置与已有初始能量
	EffectiveMaxEnergy = DefaultMaxChargeEnergy;
	EffectiveGainRate = DefaultChargeGainRate;
	InitialEnergy = 0.0f;

	if (ASC)
	{
		if (const UCPlayerAttributeSet* AttrSet = ASC->GetSet<UCPlayerAttributeSet>())
		{
			if (AttrSet->GetMaxChargeEnergy() > 0.0f)
			{
				EffectiveMaxEnergy = AttrSet->GetMaxChargeEnergy();
			}
			if (AttrSet->GetChargeEnergyGainRate() > 0.0f)
			{
				EffectiveGainRate = AttrSet->GetChargeEnergyGainRate();
			}
			InitialEnergy = FMath::Clamp(AttrSet->GetChargeEnergy(), 0.0f, EffectiveMaxEnergy);
		}
	}

	// 理论上距离满蓄还需要蓄力多久
	const float EnergyNeeded = FMath::Max(EffectiveMaxEnergy - InitialEnergy, 0.0f);
	const float TimeToFullCharge = (EffectiveGainRate > 0.0f) ? (EnergyNeeded / EffectiveGainRate) : 0.0f;

	UE_LOG(LogTemp, Log, TEXT("[%s] HeavyAttack Started. InitialEnergy: %.1f, MaxEnergy: %.1f, TimeToFull: %.2f s"),
		*GetNameSafe(PlayerCharacter), InitialEnergy, EffectiveMaxEnergy, TimeToFullCharge);

	// 4. 播放单蒙太奇 (Start -> 自动进入 Loop 循环)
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

	MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnMontageCompleted);
	MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnMontageInterrupted);
	MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnMontageCancelled);
	MontageTask->OnBlendOut.AddDynamic(this, &ThisClass::OnMontageBlendOut);
	MontageTask->ReadyForActivation();

	// 5. 监听松键 GameplayEvent 事件 (替代原有的 WaitInputRelease)
	WaitReleaseEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ReleaseEventTag);
	if (WaitReleaseEventTask)
	{
		WaitReleaseEventTask->EventReceived.AddDynamic(this, &ThisClass::OnReleaseEventReceived);
		WaitReleaseEventTask->ReadyForActivation();
	}

	// 6. 监听攻击命中事件 (由 UCAttackTraceWindow 发送)
	WaitHitEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, HitEventTag);
	if (WaitHitEventTask)
	{
		WaitHitEventTask->EventReceived.AddDynamic(this, &ThisClass::OnHitEventReceived);
		WaitHitEventTask->ReadyForActivation();
	}

	// 7. 监听满蓄力超时自动触发出招
	if (TimeToFullCharge > 0.0f)
	{
		MaxChargeDelayTask = UAbilityTask_WaitDelay::WaitDelay(this, TimeToFullCharge);
		if (MaxChargeDelayTask)
		{
			MaxChargeDelayTask->OnFinish.AddDynamic(this, &ThisClass::OnMaxChargeReached);
			MaxChargeDelayTask->ReadyForActivation();
		}
	}
	else
	{
		// 起手时若能量已满，直接触发满蓄力出招
		OnMaxChargeReached();
	}
}

void UCHeavyAttack::OnHitEventReceived(FGameplayEventData Payload)
{
	OnAttackHit(Payload);
}

void UCHeavyAttack::OnAttackHit_Implementation(const FGameplayEventData& Payload)
{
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

void UCHeavyAttack::OnReleaseEventReceived(FGameplayEventData Payload)
{
	const float Duration = GetWorld()->GetTimeSeconds() - AbilityStartTime;
	const float GainedEnergy = Duration * EffectiveGainRate;
	const float FinalEnergy = FMath::Min(InitialEnergy + GainedEnergy, EffectiveMaxEnergy);
	const bool bIsFullyCharged = (FinalEnergy >= EffectiveMaxEnergy);

	ReleaseAttack(bIsFullyCharged);
}

void UCHeavyAttack::OnMaxChargeReached()
{
	ReleaseAttack(true);
}

void UCHeavyAttack::ReleaseAttack(bool bIsFullyCharged)
{
	if (bHasReleased) return;
	bHasReleased = true;

	if (WaitReleaseEventTask) WaitReleaseEventTask->EndTask();
	if (MaxChargeDelayTask) MaxChargeDelayTask->EndTask();

	// 1. 计算最终能量及蓄力百分比
	const float HeldDuration = GetWorld()->GetTimeSeconds() - AbilityStartTime;
	const float GainedEnergy = HeldDuration * EffectiveGainRate;
	const float FinalEnergy = bIsFullyCharged ? EffectiveMaxEnergy : FMath::Min(InitialEnergy + GainedEnergy, EffectiveMaxEnergy);
	const float ChargeRatio = (EffectiveMaxEnergy > 0.0f) ? (FinalEnergy / EffectiveMaxEnergy) : 0.0f;

	UE_LOG(LogTemp, Log, TEXT("[HeavyAttack] ReleaseAttack. FullyCharged: %s, Energy: %.1f / %.1f (Ratio: %.2f)"),
		bIsFullyCharged ? TEXT("True") : TEXT("False"), FinalEnergy, EffectiveMaxEnergy, ChargeRatio);

	// 2. 调用伤害修正预留接口
	ApplyDamageModifier(FinalEnergy, EffectiveMaxEnergy, ChargeRatio, bIsFullyCharged);

	// 3. 能量扣除与清空结算 (无论满蓄与否，出招后均消耗/清空蓄力能量)：
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		if (ConsumeEnergyGEClass)
		{
			FGameplayEffectContextHandle Context = ASC->MakeEffectContext();
			Context.AddInstigator(GetAvatarActorFromActorInfo(), GetAvatarActorFromActorInfo());
			ASC->ApplyGameplayEffectToSelf(ConsumeEnergyGEClass->GetDefaultObject<UGameplayEffect>(), 1.0f, Context);
		}
		else
		{
			// 未配置 GE 时自动执行属性清零
			ASC->SetNumericAttributeBase(UCPlayerAttributeSet::GetChargeEnergyAttribute(), 0.0f);
		}
	}

	// 4. 单蒙太奇 Section 跳转：未蓄满跳 End_Normal，满蓄跳 End_Charged
	const FName TargetSection = bIsFullyCharged ? FullyChargedEndSectionName : NormalEndSectionName;
	MontageJumpToSection(TargetSection);
}

void UCHeavyAttack::ApplyDamageModifier_Implementation(float CurrentEnergy, float MaxEnergy, float ChargeRatio, bool bIsFullyCharged)
{
	// 预留接口：后续可通过 SetByCaller 或施加临时 DamageBuff GE 修正伤害
}

void UCHeavyAttack::EndAbility(const FGameplayAbilitySpecHandle Handle,
                               const FGameplayAbilityActorInfo* ActorInfo,
                               const FGameplayAbilityActivationInfo ActivationInfo,
                               bool bReplicateEndAbility,
                               bool bWasCancelled)
{
	if (WaitHitEventTask)
	{
		WaitHitEventTask->EndTask();
	}

	if (bWasCancelled)
	{
		MontageStop();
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

void UCHeavyAttack::OnMontageCompleted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UCHeavyAttack::OnMontageInterrupted()
{
	if (ACPlayerCharacter* PC = Cast<ACPlayerCharacter>(GetAvatarActorFromActorInfo()))
	{
		if (UCCombatComponent* CombatComp = PC->GetCombatComponent())
		{
			CombatComp->ClearPreInput();
		}
	}

	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UCHeavyAttack::OnMontageCancelled()
{
	if (ACPlayerCharacter* PC = Cast<ACPlayerCharacter>(GetAvatarActorFromActorInfo()))
	{
		if (UCCombatComponent* CombatComp = PC->GetCombatComponent())
		{
			CombatComp->ClearPreInput();
		}
	}

	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UCHeavyAttack::OnMontageBlendOut()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
