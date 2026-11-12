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
#include "Damage/CCombatDamageLibrary.h"
#include "Utils/CGameFunctionLibrary.h"

UCNormalAttack::UCNormalAttack()
{
	HitEventTag = CTags::Event::Combat::Hit;

	FGameplayTagContainer Tags;
	Tags.AddTag(CTags::Input::NormalAttack);
	// Attacking 需同时作为资产标签：引擎 CancelAbilitiesWithTag/BlockAbilitiesWithTag 只按
	// AbilityTags(资产标签) 匹配，闪避(GA_Dodge)/死亡(GA_Dead) 依赖它取消普攻后摇
	Tags.AddTag(CTags::Action::State::Attacking);
	SetAssetTags(Tags);

	// 普攻激活期间赋予角色 Attacking 状态标签
	ActivationOwnedTags.AddTag(CTags::Action::State::Attacking);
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

	// 3. 计算并注入 Motion Warping 目标（朝向转向与吸附突进）
	if (bEnableCombatMotionWarping)
	{
		UCGameFunctionLibrary::UpdateCombatMotionWarpTarget(
			PlayerCharacter,
			WarpTargetName,
			MaxWarpDistance,
			WarpTargetOffsetDistance
		);
	}

	// 4. 监听攻击扫掠命中的 GameplayEvent (由 UCBaseAttackTraceWindow 发送，支持多段多段伤害)
	WaitHitEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this,
		HitEventTag,
		nullptr,
		false, // OnlyTriggerOnce: false 允许同一次技能中多段连续攻击结算伤害
		false  // OnlyMatchExact: false
	);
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
	// 只结算"自己打出去"的命中：伤害库第 5 步派发给受击者的同 tag 事件（Target=自己）忽略，
	// 防御攻击 GA 存活期间受击事件构成自伤循环（敌人侧 UCEnemyNormalAttack 已踩坑，同源防御）
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Avatar || Payload.Target.Get() == Avatar) return;
	if (Payload.Instigator.Get() != Avatar) return;
	OnAttackHit(Payload);
}

void UCNormalAttack::OnAttackHit_Implementation(const FGameplayEventData& Payload)
{
	AActor* TargetActor = const_cast<AActor*>(Payload.Target.Get());
	if (!TargetActor) return;

	// 组装通用伤害参数包，移交 UCCombatDamageLibrary 进行统一计算与打击反馈分发
	FCDamageEffectParams DamageParams;
	DamageParams.SourceActor = GetAvatarActorFromActorInfo();
	DamageParams.TargetActor = TargetActor;

	if (const FHitResult* Hit = Payload.ContextHandle.GetHitResult())
	{
		DamageParams.HitResult = *Hit;
	}

	DamageParams.BaseDamage = BaseDamage;
	DamageParams.ChargeMultiplier = 1.0f;
	DamageParams.PoiseDamage = PoiseDamage;
	DamageParams.HitStopDuration = HitStopDuration;
	DamageParams.HitReaction = HitReactionLevel;
	DamageParams.KnockupTier = KnockupTier;
	DamageParams.DamageEffectClass = DamageEffectClass;

	UCCombatDamageLibrary::ApplyDamageEffect(DamageParams);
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
