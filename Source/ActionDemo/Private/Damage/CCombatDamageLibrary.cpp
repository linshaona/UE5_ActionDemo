// make by linshao

#include "Damage/CCombatDamageLibrary.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystemComponent.h"
#include "Character/CBaseCharacter.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameplayTags/Tags.h"
#include "Utils/CGameFunctionLibrary.h"

bool UCCombatDamageLibrary::ApplyDamageEffect(const FCDamageEffectParams& DamageParams)
{
	AActor* SourceActor = DamageParams.SourceActor.Get();
	AActor* TargetActor = DamageParams.TargetActor.Get();
	//UE_LOG(LogTemp,Display,TEXT("UCCombatDamageLibrary::ApplyDamageEffect,Call by %s to %s"),*SourceActor->GetName(),*TargetActor->GetName());
	if (!SourceActor || !TargetActor)
	{
		return false;
	}

	// 0. 【联机队伍过滤】统一入口：协作模式下玩家免伤队友，PvP 下仅跨队可伤；单机直接放行
	if (!UCGameFunctionLibrary::CanDamage(SourceActor, TargetActor))
	{
		return false;
	}

	UAbilitySystemComponent* SourceASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(SourceActor);
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(TargetActor);

	if (!SourceASC || !TargetASC)
	{
		return false;
	}

	// 1. 【最高优先级】完美闪避检测 (PerfectDodge)：
	// 若目标处于完美闪避判定窗口，派发完美闪避事件并彻底阻断后续伤害、受击打断与受击动画
	if (TargetASC->HasMatchingGameplayTag(CTags::Abilities::State::PerfectDodge))
	{
		FGameplayEventData Payload;
		Payload.EventTag = CTags::Event::Combat::PerfectDodgeTriggered;
		Payload.Instigator = SourceActor;
		Payload.Target = TargetActor;

		TargetASC->HandleGameplayEvent(CTags::Event::Combat::PerfectDodgeTriggered, &Payload);
		return false;
	}

	// 2. 【次高优先级】普通无敌状态检测 (Invincible)：
	// 若目标处于翻滚无敌帧或起身保护等状态，完全免疫伤害与受击表现
	if (TargetASC->HasMatchingGameplayTag(CTags::Abilities::State::Invincible))
	{
		return false;
	}

	// 3. 【常规受击结算】创建并装配 EffectContext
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
			// 受击等级随 Spec 传递：致死结算(GA_Dead)据此判定大击杀死亡（与 LargeHit 同源判定）
			SpecHandle.Data->SetSetByCallerMagnitude(CTags::Data::Damage::HitReaction, static_cast<float>(DamageParams.HitReaction));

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

	// 致死判定：上面的伤害 GE 为瞬时类型，在服务器上内联结算完毕。
	// 若目标已死亡(GA_Dead 已被属性集触发并赋予 Status.Dead)，则跳过后续受击表现——
	// 死亡 Cue 已接管表现层，此刻再播受击蒙太奇会在同一动画槽位上顶掉死亡蒙太奇
	const bool bKillingBlow = TargetASC->HasMatchingGameplayTag(CTags::Status::Dead);

	// 3.5 【击飞类受击】服务端施加击飞位移并置位击飞状态（须先于受击 Cue 执行，
	// 使 Cue 端的蒙太奇静默检查能读到最新状态）。致死一击交给布娃娃表现，不再击飞
	if (!bKillingBlow)
	{
		const FVector LaunchDirection = (TargetActor->GetActorLocation() - SourceActor->GetActorLocation()).GetSafeNormal2D();
		ApplyReactionLaunch(TargetActor, LaunchDirection, DamageParams.HitReaction);
	}

	// 4. 触发受击与卡肉表现 GameplayCue (广播给全端: Server, AutonomousProxy, SimulatedProxy)
	if (!bKillingBlow && (DamageParams.HitReaction != EHitReactionLevel::None || DamageParams.HitStopDuration > 0.0f))
	{
		// UE_LOG(LogTemp,Display,TEXT("GameplayCue is activate"))
		FGameplayCueParameters CueParams;
		CueParams.EffectCauser = SourceActor;
		CueParams.Instigator = SourceActor;
		CueParams.SourceObject = SourceActor;
		CueParams.RawMagnitude = static_cast<float>(DamageParams.HitReaction);
		// 将卡肉时长注入 NormalizedMagnitude，交由各端本地表现层执行局部骨骼动画慢放/顿帧
		CueParams.NormalizedMagnitude = DamageParams.HitStopDuration;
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
	// （致死一击不派发：目标已死亡，UCHitReact 无需响应）
	if (!bKillingBlow)
	{
		FGameplayEventData TargetHitPayload;
		TargetHitPayload.EventTag = CTags::Event::Combat::Hit;
		TargetHitPayload.Instigator = SourceActor;
		TargetHitPayload.Target = TargetActor;
		TargetHitPayload.EventMagnitude = static_cast<float>(DamageParams.HitReaction);
		TargetHitPayload.ContextHandle = ContextHandle;
		TargetASC->HandleGameplayEvent(CTags::Event::Combat::Hit, &TargetHitPayload);
	}

	return true;
}

void UCCombatDamageLibrary::TriggerHitStop(AActor* Attacker, AActor* Victim, float Duration, float TimeDilation)
{
	// 废弃直接修改 Actor->CustomTimeDilation 的物理级卡肉，防止多人网络同步时移动组件出现位置撕裂与拉回
}

void UCCombatDamageLibrary::ApplyKnockback(AActor* Victim, const FVector& KnockbackDirection, float ImpulseStrength)
{
	if (!Victim || ImpulseStrength <= 0.0f) return;

	ACharacter* Char = Cast<ACharacter>(Victim);
	if (!Char) return;

	// 击飞状态置位（复制到各端，受击表现层据此静默受击蒙太奇）
	if (ACBaseCharacter* BaseChar = Cast<ACBaseCharacter>(Victim))
	{
		BaseChar->BeginLaunchState();
	}

	FVector LaunchDir = KnockbackDirection.GetSafeNormal();
	// 略微带有一点向上抛起的分量，增强打击感
	LaunchDir.Z = FMath::Max(LaunchDir.Z, 0.2f);
	LaunchDir.Normalize();

	Char->LaunchCharacter(LaunchDir * ImpulseStrength, true, true);
}

void UCCombatDamageLibrary::ApplyReactionLaunch(AActor* Victim, const FVector& AttackDirection, EHitReactionLevel ReactionLevel)
{
	if (!Victim) return;

	// 击退沿 攻击者→受击者 的水平方向推离
	const FVector Dir = AttackDirection.GetSafeNormal2D();

	switch (ReactionLevel)
	{
	case EHitReactionLevel::KnockUp:
		// 纵向挑飞：向上为主、少量水平退离，浮空期可被追击
		ApplyKnockback(Victim, Dir * 0.35f + FVector::UpVector, 650.0f);
		break;
	case EHitReactionLevel::BlowAway:
		// 水平大击飞：低抛物线向后翻滚
		ApplyKnockback(Victim, Dir + FVector::UpVector * 0.4f, 850.0f);
		break;
	default:
		break;
	}
}
