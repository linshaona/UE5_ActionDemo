// make by linshao

#include "AbilitySystem/Abilities/Player/CShockwaveGA.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Camera/CameraShakeBase.h"
#include "Damage/CCombatDamageLibrary.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Gameobjects/CShockwaveActor.h"
#include "GameplayTags/Tags.h"

UCShockwaveGA::UCShockwaveGA()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	// 输入侧激活 tag：TryActivateAbilitiesByTag(CTags.Abilities.Player.Shockwave)
	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(CTags::Abilities::Player::Shockwave);
	SetAssetTags(AssetTags);

	// 攻击期间赋予 Attacking 状态标签（打断/锁逻辑与普攻同规则）
	ActivationOwnedTags.AddTag(CTags::Action::State::Attacking);

	// 默认监听蒙太奇生成帧事件
	SpawnEventTag = CTags::Event::Combat::Shockwave;
}

void UCShockwaveGA::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                    const FGameplayAbilityActorInfo* ActorInfo,
                                    const FGameplayAbilityActivationInfo ActivationInfo,
                                    const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	// 1. 校验 Avatar 并提交（Cost/Cooldown GE 由 GA 资产配置）
	AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Avatar || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 2. 监听蒙太奇生成帧事件（冲击帧 Send Gameplay Event 触发，单次生成）
	WaitSpawnTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this,
		SpawnEventTag,
		nullptr,
		true,  // OnlyTriggerOnce
		false  // OnlyMatchExact
	);
	if (WaitSpawnTask)
	{
		WaitSpawnTask->EventReceived.AddDynamic(this, &ThisClass::OnSpawnShockwaveEventReceived);
		WaitSpawnTask->ReadyForActivation();
	}

	// 3. 播放技能蒙太奇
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

void UCShockwaveGA::OnSpawnShockwaveEventReceived(FGameplayEventData Payload)
{
	SpawnShockwave();
}

void UCShockwaveGA::SpawnShockwave()
{
	AActor* Avatar = GetAvatarActorFromActorInfo();
	UWorld* World = GetWorld();
	if (!Avatar || !World || !Avatar->HasAuthority())
	{
		return;
	}

	// 在角色脚下生成波实体（复制 Actor，客户端表现经 CurrentRadius OnRep 驱动）
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = Avatar;
	SpawnParams.Instigator = Cast<APawn>(Avatar);
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	FCDamageEffectParams Params;
	Params.SourceActor = Avatar;
	Params.BaseDamage = BaseDamage;
	Params.ChargeMultiplier = 1.0f;
	Params.PoiseDamage = PoiseDamage;
	Params.HitStopDuration = HitStopDuration;
	Params.HitReaction = HitReactionLevel;
	Params.KnockupTier = KnockupTier;
	Params.DamageEffectClass = DamageEffectClass;

	ACShockwaveActor* Wave = World->SpawnActor<ACShockwaveActor>(
		ACShockwaveActor::StaticClass(),
		Avatar->GetActorLocation(),
		Avatar->GetActorRotation(),
		SpawnParams);

	if (Wave)
	{
		Wave->InitializeShockwave(Params,
			WaveInitialRadius, WaveInitialSpeed, WaveAcceleration,
			WaveMaxSpeed, WaveMaxRadius, WaveHalfHeight,
			WaveFX, bDowngradeTierByDistance, FullTierRadius,
			bDrawDebug);
	}

	// 震屏：服务器调用 Client RPC 分发至各玩家相机本地播放
	if (CameraShakeClass)
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (APlayerController* PC = It->Get())
			{
				PC->ClientStartCameraShake(CameraShakeClass, CameraShakeScale);
			}
		}
	}
}

void UCShockwaveGA::EndAbility(const FGameplayAbilitySpecHandle Handle,
                               const FGameplayAbilityActorInfo* ActorInfo,
                               const FGameplayAbilityActivationInfo ActivationInfo,
                               bool bReplicateEndAbility,
                               bool bWasCancelled)
{
	if (WaitSpawnTask)
	{
		WaitSpawnTask->EndTask();
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UCShockwaveGA::OnMontageCompleted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UCShockwaveGA::OnMontageInterrupted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UCShockwaveGA::OnMontageCancelled()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UCShockwaveGA::OnMontageBlendOut()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
