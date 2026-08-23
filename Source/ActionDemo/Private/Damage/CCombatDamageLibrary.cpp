// make by linshao

#include "Damage/CCombatDamageLibrary.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameplayTags/Tags.h"

bool UCCombatDamageLibrary::ApplyDamageEffect(const FCDamageEffectParams& DamageParams)
{
	AActor* SourceActor = DamageParams.SourceActor.Get();
	AActor* TargetActor = DamageParams.TargetActor.Get();
	//UE_LOG(LogTemp,Display,TEXT("UCCombatDamageLibrary::ApplyDamageEffect,Call by %s to %s"),*SourceActor->GetName(),*TargetActor->GetName());
	if (!SourceActor || !TargetActor)
	{
		return false;
	}

	UAbilitySystemComponent* SourceASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(SourceActor);
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(TargetActor);

	if (!SourceASC || !TargetASC)
	{
		return false;
	}

	// 1. 创建并装配 EffectContext
	FGameplayEffectContextHandle ContextHandle = SourceASC->MakeEffectContext();
	ContextHandle.AddInstigator(SourceActor, SourceActor);
	if (DamageParams.HitResult.bBlockingHit || DamageParams.HitResult.Time > 0.0f)
	{
		ContextHandle.AddHitResult(DamageParams.HitResult);
	}

	// 2. 如果配置了 DamageEffectClass，则创建并应用伤害 GE
	if (DamageParams.DamageEffectClass)
	{
		FGameplayEffectSpecHandle SpecHandle = SourceASC->MakeOutgoingSpec(
			DamageParams.DamageEffectClass,
			1.0f,
			ContextHandle
		);

		if (SpecHandle.IsValid())
		{
			// 注入 SetByCaller 动态参数
			SpecHandle.Data->SetSetByCallerMagnitude(CTags::Data::Damage::Base, DamageParams.BaseDamage);
			SpecHandle.Data->SetSetByCallerMagnitude(CTags::Data::Damage::ChargeMultiplier, DamageParams.ChargeMultiplier);
			SpecHandle.Data->SetSetByCallerMagnitude(CTags::Data::Damage::Poise, DamageParams.PoiseDamage);

			// 将伤害 GE 应用至受击目标 TargetASC
			SourceASC->ApplyGameplayEffectSpecToTarget(*SpecHandle.Data.Get(), TargetASC);
		}
	}

	// 3. 在服务器打断受击目标的攻击动作状态
	if (TargetActor->HasAuthority() || TargetASC->IsOwnerActorAuthoritative())
	{
		FGameplayTagContainer AttackCancelTags;
		AttackCancelTags.AddTag(CTags::Action::State::Attacking);
		AttackCancelTags.AddTag(CTags::Action::State::WaveAttacking);
		AttackCancelTags.AddTag(CTags::Action::State::HeavyAttacking);
		TargetASC->CancelAbilities(&AttackCancelTags);
	}

	// 4. 触发受击 GameplayCue (广播给全端: Server, AutonomousProxy, SimulatedProxy 播放受击动画与反馈)
	if (DamageParams.HitReaction != EHitReactionLevel::None)
	{
		UE_LOG(LogTemp,Display,TEXT("GameplayCue is activate"))
		FGameplayCueParameters CueParams;
		CueParams.EffectCauser = SourceActor;
		CueParams.Instigator = SourceActor;
		CueParams.SourceObject = SourceActor;
		CueParams.RawMagnitude = static_cast<float>(DamageParams.HitReaction);
		CueParams.EffectContext = ContextHandle;
		if (DamageParams.HitResult.bBlockingHit)
		{
			CueParams.Location = DamageParams.HitResult.ImpactPoint;
			CueParams.Normal = DamageParams.HitResult.ImpactNormal;
		}
		else
		{
			CueParams.Location = TargetActor->GetActorLocation();
			CueParams.Normal = (SourceActor->GetActorLocation() - TargetActor->GetActorLocation()).GetSafeNormal2D();
		}

		TargetASC->ExecuteGameplayCue(CTags::GameplayCue::Combat::HitReact, CueParams);
	}

	// 5. 向受击目标派发 Hit GameplayEvent，保留给其他可能监听 Hit 事件的系统使用
	FGameplayEventData TargetHitPayload;
	TargetHitPayload.EventTag = CTags::Event::Combat::Hit;
	TargetHitPayload.Instigator = SourceActor;
	TargetHitPayload.Target = TargetActor;
	TargetHitPayload.EventMagnitude = static_cast<float>(DamageParams.HitReaction);
	TargetHitPayload.ContextHandle = ContextHandle;
	TargetASC->HandleGameplayEvent(CTags::Event::Combat::Hit, &TargetHitPayload);

	// 6. 触发卡肉/打击感顿帧 (HitStop)
	if (DamageParams.HitStopDuration > 0.0f)
	{
		TriggerHitStop(SourceActor, TargetActor, DamageParams.HitStopDuration, DamageParams.HitStopTimeDilation);
	}

	return true;
}

void UCCombatDamageLibrary::TriggerHitStop(AActor* Attacker, AActor* Victim, float Duration, float TimeDilation)
{
	if (!Attacker && !Victim) return;

	UWorld* World = Attacker ? Attacker->GetWorld() : (Victim ? Victim->GetWorld() : nullptr);
	if (!World) return;

	// 设置时间膨胀（顿帧慢动作）
	const float ClampedDilation = FMath::Clamp(TimeDilation, 0.001f, 1.0f);

	TWeakObjectPtr<AActor> WeakAttacker = Attacker;
	TWeakObjectPtr<AActor> WeakVictim = Victim;

	if (Attacker)
	{
		Attacker->CustomTimeDilation = ClampedDilation;
	}
	if (Victim)
	{
		Victim->CustomTimeDilation = ClampedDilation;
	}

	// 利用世界 Timer 在 Duration 之后恢复时间膨胀
	FTimerDelegate TimerDel;
	TimerDel.BindLambda([WeakAttacker, WeakVictim]()
	{
		if (AActor* Act = WeakAttacker.Get())
		{
			Act->CustomTimeDilation = 1.0f;
		}
		if (AActor* Vic = WeakVictim.Get())
		{
			Vic->CustomTimeDilation = 1.0f;
		}
	});

	FTimerHandle HitStopTimerHandle;
	World->GetTimerManager().SetTimer(HitStopTimerHandle, TimerDel, Duration, false);
}

void UCCombatDamageLibrary::ApplyKnockback(AActor* Victim, const FVector& KnockbackDirection, float ImpulseStrength)
{
	if (!Victim || ImpulseStrength <= 0.0f) return;

	if (ACharacter* Char = Cast<ACharacter>(Victim))
	{
		FVector LaunchDir = KnockbackDirection.GetSafeNormal();
		// 略微带有一点向上抛起的分量，增强打击感
		LaunchDir.Z = FMath::Max(LaunchDir.Z, 0.2f);
		LaunchDir.Normalize();

		Char->LaunchCharacter(LaunchDir * ImpulseStrength, true, true);
	}
}
