// make by linshao

#include "AbilitySystem/Abilities/Player/CDodge.h"
#include "AbilitySystem/Abilities/Player/CHeavyAttack.h"

#include "AbilitySystemComponent.h"
#include "MotionWarpingComponent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Character/CPlayerCharacter.h"
#include "GameplayTags/Tags.h"
#include "Net/UnrealNetwork.h"
#include "Utils/CGameFunctionLibrary.h"
#include "Utils/UCustomDefinition.h"
#include "Kismet/GameplayStatics.h"
#include "Components/CCharacterMovementComponent.h"

UCDodge::UCDodge()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	SetAssetTags(FGameplayTagContainer(CTags::Input::Dodge));

	// 闪避激活期间赋予角色 Dodging 状态标签
	ActivationOwnedTags.AddTag(CTags::Action::State::Dodging);

	// 闪避激活时打断普攻、剑气与冲刺；重击由 CommitExecute 显式取消。
	CancelAbilitiesWithTag.AddTag(CTags::Action::State::Attacking);
	CancelAbilitiesWithTag.AddTag(CTags::Action::State::WaveAttacking);
	CancelAbilitiesWithTag.AddTag(CTags::Action::State::Sprinting);
}

void UCDodge::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	bHasTriggeredPerfectDodge = false;

	AActor* AvatarActor = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	const FString NetRoleStr = AvatarActor ? (AvatarActor->HasAuthority() ? TEXT("Server") : TEXT("Client")) : TEXT("Unknown");
	UE_LOG(LogTemp, Warning, TEXT("[CDodge::ActivateAbility][%s] Activated for Actor [%s]"), *NetRoleStr, *GetNameSafe(AvatarActor));

	ACPlayerCharacter* PlayerCharacter = Cast<ACPlayerCharacter>(AvatarActor);
	if (!PlayerCharacter || !DodgeMontage || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		UE_LOG(LogTemp, Warning, TEXT("[CDodge::ActivateAbility][%s] Failed to commit or missing montage/character! Ending ability..."), *NetRoleStr);
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (UCCharacterMovementComponent* Movement = Cast<UCCharacterMovementComponent>(PlayerCharacter->GetCharacterMovement()))
	{
		Movement->BeginDodgePawnCollisionOverride();
	}

	// 1. 通过获取输入与移动方向计算对应的 Section 名字
	const float DirectionDeg = UCGameFunctionLibrary::GetForwardDirection(PlayerCharacter);
	const ECustomDirection DodgeDirection = UCGameFunctionLibrary::GetDirection(DirectionDeg);
	CurrentDodgeSectionName = UCGameFunctionLibrary::GetDirectionName(DodgeDirection);

	// 2. 注册监听完美闪避事件 (CTags::Event::Combat::PerfectDodgeTriggered)
	WaitEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this,
		CTags::Event::Combat::PerfectDodgeTriggered,
		nullptr,
		true, // 仅触发一次
		false
	);

	if (WaitEventTask)
	{
		WaitEventTask->EventReceived.AddDynamic(this, &UCDodge::OnPerfectDodgeTriggered);
		WaitEventTask->ReadyForActivation();
	}

	// 3. 播放普通闪避蒙太奇
	MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this,
		NAME_None,
		DodgeMontage,
		PlayRate,
		CurrentDodgeSectionName
	);

	if (!MontageTask)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	MontageTask->OnCompleted.AddDynamic(this, &UCDodge::OnMontageCompleted);
	MontageTask->OnInterrupted.AddDynamic(this, &UCDodge::OnMontageInterrupted);
	MontageTask->OnCancelled.AddDynamic(this, &UCDodge::OnMontageCancelled);
	MontageTask->OnBlendOut.AddDynamic(this, &UCDodge::OnMontageBlendOut);

	MontageTask->ReadyForActivation();
}

void UCDodge::CommitExecute(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	if (UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get())
	{
		// 提交检查已通过，先结束重击蓄力，避免翻滚扣空体力时触发重击自动出招。
		FScopedAbilityListLock AbilityListLock(*ASC);
		for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
		{
			if (Spec.IsActive())
			{
				if (UCHeavyAttack* HeavyAttack = Cast<UCHeavyAttack>(Spec.GetPrimaryInstance()))
				{
					HeavyAttack->CancelFromDodge();
				}
			}
		}
	}

	Super::CommitExecute(Handle, ActorInfo, ActivationInfo);
}

void UCDodge::OnPerfectDodgeTriggered(FGameplayEventData Payload)
{
	if (bHasTriggeredPerfectDodge)
	{
		return;
	}
	bHasTriggeredPerfectDodge = true;

	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!AvatarActor || !ASC)
	{
		return;
	}

	// 1. 服务端应用完美闪避专属 GameplayEffect (GE)
	// GAS 底层会自动将该 GE 的状态、赋予的 Tags 和属性变更同步/复制到客户端
	if (PerfectDodgeEffectClass && HasAuthority(&CurrentActivationInfo))
	{
		FGameplayEffectContextHandle EffectContext = ASC->MakeEffectContext();
		EffectContext.AddInstigator(AvatarActor, AvatarActor);
		EffectContext.AddSourceObject(this);

		const FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(
			PerfectDodgeEffectClass,
			GetAbilityLevel(), 
			EffectContext
		);

		if (SpecHandle.IsValid())
		{
			ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
			UE_LOG(LogTemp, Display, TEXT("[%s] Perfect Dodge GE Applied: %s"), *GetNameSafe(AvatarActor), *GetNameSafe(PerfectDodgeEffectClass));
		}
	}

	// 2. 服务端派发 GameplayCue 同步全端表现 (GC_PerfectDodge 自动复制到所有客户端执行本地 Jump Section 与慢动作)
	FGameplayCueParameters CueParams;
	CueParams.Instigator = AvatarActor;
	CueParams.SourceObject = AvatarActor;
	CueParams.Location = AvatarActor->GetActorLocation();
	CueParams.RawMagnitude = 0.2f;         // 慢动作倍率
	CueParams.NormalizedMagnitude = 0.25f; // 慢动作持续时间 (真实秒数)

	ASC->ExecuteGameplayCue(CTags::GameplayCue::Combat::PerfectDodgeCue, CueParams);
	UE_LOG(LogTemp, Warning, TEXT("[%s] Perfect Dodge Triggered!"), *GetNameSafe(AvatarActor));
}

void UCDodge::OnMontageCompleted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UCDodge::OnMontageInterrupted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UCDodge::OnMontageCancelled()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UCDodge::OnMontageBlendOut()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UCDodge::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	ACharacter* Character = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (UCCharacterMovementComponent* Movement = Character
		? Cast<UCCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr)
	{
		Movement->EndDodgePawnCollisionOverride();
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

