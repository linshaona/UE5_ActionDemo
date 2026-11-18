// make by linshao

#include "AbilitySystem/Abilities/Enemy/Boris/CSecondaryBlast.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Camera/CameraShakeBase.h"
#include "Damage/CCombatDamageLibrary.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTags/Tags.h"
#include "Utils/CGameFunctionLibrary.h"

UCSecondaryBlast::UCSecondaryBlast()
{
	// 默认监听蒙太奇冲击帧事件
	BlastEventTag = CTags::Event::Combat::Blast;
}

void UCSecondaryBlast::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                       const FGameplayAbilityActorInfo* ActorInfo,
                                       const FGameplayAbilityActivationInfo ActivationInfo,
                                       const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	// 1. 校验 Avatar 并提交（Cost/Cooldown GE 由蓝图子类在 GA 资产上配置）
	AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Avatar || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 2. 监听爆发时机 (蒙太奇冲击帧 AN_SendEventToActor 触发，单次爆发)
	WaitBlastEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this,
		BlastEventTag,
		nullptr,
		true,  // OnlyTriggerOnce: 单次爆发
		false  // OnlyMatchExact: false
	);
	if (WaitBlastEventTask)
	{
		WaitBlastEventTask->EventReceived.AddDynamic(this, &ThisClass::OnBlastEventReceived);
		WaitBlastEventTask->ReadyForActivation();
	}

	// 3. 播放爆发蒙太奇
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

void UCSecondaryBlast::OnBlastEventReceived(FGameplayEventData Payload)
{
	OnBlast(Payload);
}

void UCSecondaryBlast::OnBlast_Implementation(const FGameplayEventData& Payload)
{
	AActor* Avatar = GetAvatarActorFromActorInfo();
	UWorld* World = GetWorld();
	if (!Avatar || !World)
	{
		return;
	}

	const FVector BlastCenter = Avatar->GetActorLocation();
	const bool bKnockupClass = HitReactionLevel == EHitReactionLevel::KnockUp
		|| HitReactionLevel == EHitReactionLevel::BlowAway;

	// 1. 爆点径向球形 Overlap 收集目标（队友过滤复用统一队伍规则，死亡/无敌由伤害库收口）
	TArray<AActor*> Targets;
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(Avatar);
	World->OverlapMultiByObjectType(Overlaps,
		BlastCenter,
		FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(OuterRadius),
		QueryParams);

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Overlapped = Overlap.GetActor();
		if (!Overlapped || !Cast<ACharacter>(Overlapped) || Targets.Contains(Overlapped))
		{
			continue;
		}
		if (!UCGameFunctionLibrary::CanDamage(Avatar, Overlapped))
		{
			continue;
		}
		Targets.Add(Overlapped);
	}

	// 2a. 非击飞类等级：先做带距离衰减的径向推动（此等级下伤害库不产生位移）
	if (!bKnockupClass)
	{
		UCCombatDamageLibrary::ApplyRadialKnockback(Avatar, Targets,
			InnerRadius, OuterRadius, LaunchForceMagnitude, RotationAngle);
	}

	// 2b. 逐目标统一伤害结算，按爆点距离分区：内圈(0~InnerRadius)按配置等级满挡击飞，
	// 外圈(InnerRadius~OuterRadius)降级 Heavy（伤害+削韧+Heavy受击，不产生击飞位移；
	// 滞空目标会被伤害库空中 Heavy 升级规则自动抬回击飞，Boss 等击飞免疫目标稳定 Heavy 受击）。
	// Overlap 半径即 OuterRadius，r2 外目标根本不会进入本列表
	for (AActor* Target : Targets)
	{
		const float Distance = FVector::Dist(BlastCenter, Target->GetActorLocation());
		if (Distance > OuterRadius)
		{
			continue;
		}

		FCDamageEffectParams DamageParams;
		DamageParams.SourceActor = Avatar;
		DamageParams.TargetActor = Target;
		DamageParams.BaseDamage = BaseDamage;
		DamageParams.ChargeMultiplier = 1.0f;
		DamageParams.PoiseDamage = PoiseDamage;
		DamageParams.HitStopDuration = HitStopDuration;
		DamageParams.HitReaction = (bKnockupClass && Distance > InnerRadius)
			? EHitReactionLevel::Heavy
			: HitReactionLevel;
		DamageParams.KnockupTier = KnockupTier;
		DamageParams.DamageEffectClass = DamageEffectClass;

		UCCombatDamageLibrary::ApplyDamageEffect(DamageParams);
	}

	// 3. 震屏：服务器调用 Client RPC 分发至范围内各玩家相机本地播放
	if (CameraShakeClass)
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (!PC) continue;

			float EffectiveScale = CameraShakeScale;
			if (CameraShakeOuterRadius > 0.0f)
			{
				if (const APawn* PlayerPawn = PC->GetPawn())
				{
					const float Dist = FVector::Dist(BlastCenter, PlayerPawn->GetActorLocation());
					if (Dist >= CameraShakeOuterRadius)
					{
						continue;
					}
					EffectiveScale *= FMath::GetMappedRangeValueClamped(
						FVector2D(InnerRadius, CameraShakeOuterRadius), FVector2D(1.0f, 0.2f), Dist);
				}
			}

			PC->ClientStartCameraShake(CameraShakeClass, EffectiveScale);
		}
	}
}

void UCSecondaryBlast::EndAbility(const FGameplayAbilitySpecHandle Handle,
                                  const FGameplayAbilityActorInfo* ActorInfo,
                                  const FGameplayAbilityActivationInfo ActivationInfo,
                                  bool bReplicateEndAbility,
                                  bool bWasCancelled)
{
	if (WaitBlastEventTask)
	{
		WaitBlastEventTask->EndTask();
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UCSecondaryBlast::OnMontageCompleted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UCSecondaryBlast::OnMontageInterrupted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UCSecondaryBlast::OnMontageCancelled()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UCSecondaryBlast::OnMontageBlendOut()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
