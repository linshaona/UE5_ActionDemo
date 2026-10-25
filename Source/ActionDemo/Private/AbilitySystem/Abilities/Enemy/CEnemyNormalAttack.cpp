// make by linshao

#include "AbilitySystem/Abilities/Enemy/CEnemyNormalAttack.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Character/CBaseEnemyCharacter.h"
#include "Damage/CCombatDamageLibrary.h"
#include "GameplayTags/Tags.h"

UCEnemyNormalAttack::UCEnemyNormalAttack()
{
	// 默认监听命中事件 Tag
	HitEventTag = CTags::Event::Combat::Hit;
}

void UCEnemyNormalAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                         const FGameplayAbilityActorInfo* ActorInfo,
                                         const FGameplayAbilityActivationInfo ActivationInfo,
                                         const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	// 1. Cast 为敌人基类并校验提交
	ACBaseEnemyCharacter* EnemyCharacter = Cast<ACBaseEnemyCharacter>(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr);
	if (!EnemyCharacter || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 2. 监听攻击命中事件 (由 ANS_AttackTrace 触发)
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

	// 3. 播放攻击蒙太奇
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
}

void UCEnemyNormalAttack::OnHitEventReceived(FGameplayEventData Payload)
{
	// 只结算"自己打出去"的命中：伤害库第 5 步会给受击者派发同 tag 的受击事件（Target=自己），
	// 必须忽略——否则攻击 GA 存活期间（如 Boss 硬直保护模式不再被打断、监听器常驻）受击事件
	// 会构成自伤循环：受击 event → OnAttackHit(自己打自己) → 伤害库再派发受击 event → ...
	// 每帧数次直到血量耗尽（2026-10-25 Boris M01/M02 被一打即死的实际根因）
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Avatar || Payload.Target.Get() == Avatar) return;
	if (Payload.Instigator.Get() != Avatar) return;
	OnAttackHit(Payload);
}

void UCEnemyNormalAttack::OnAttackHit_Implementation(const FGameplayEventData& Payload)
{
	AActor* TargetActor = const_cast<AActor*>(Payload.Target.Get());
	if (!TargetActor) return;

	// 组装通用伤害参数包，移交 UCCombatDamageLibrary 进行统一计算与打击反馈（受击卡肉、硬直反馈与伤害结算）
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

void UCEnemyNormalAttack::EndAbility(const FGameplayAbilitySpecHandle Handle,
                                    const FGameplayAbilityActorInfo* ActorInfo,
                                    const FGameplayAbilityActivationInfo ActivationInfo,
                                    bool bReplicateEndAbility,
                                    bool bWasCancelled)
{
	if (WaitHitEventTask)
	{
		WaitHitEventTask->EndTask();
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UCEnemyNormalAttack::OnMontageCompleted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UCEnemyNormalAttack::OnMontageInterrupted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UCEnemyNormalAttack::OnMontageCancelled()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UCEnemyNormalAttack::OnMontageBlendOut()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
