// make by linshao

#include "AbilitySystem/Abilities/Player/CDodge.h"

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
#include "Components/CapsuleComponent.h"

UCDodge::UCDodge()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	SetAssetTags(FGameplayTagContainer(CTags::Input::Dodge));

	// 闪避激活期间赋予角色 Dodging 状态标签
	ActivationOwnedTags.AddTag(CTags::Action::State::Dodging);

	// 闪避激活时打断当前进行中的各类攻击与冲刺
	CancelAbilitiesWithTag.AddTag(CTags::Action::State::Attacking);
	CancelAbilitiesWithTag.AddTag(CTags::Action::State::WaveAttacking);
	CancelAbilitiesWithTag.AddTag(CTags::Action::State::HeavyAttacking);
	CancelAbilitiesWithTag.AddTag(CTags::Action::State::Sprinting);
}

void UCDodge::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	bHasTriggeredPerfectDodge = false;

	// UE_LOG(LogTemp, Display, TEXT("Dodge ability is called"));
	ACPlayerCharacter* PlayerCharacter = Cast<ACPlayerCharacter>(ActorInfo->AvatarActor.Get());
	if (!PlayerCharacter || !CommitAbility(Handle, ActorInfo, ActivationInfo) || !DodgeMontage)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 闪避期间忽略与其它 Pawn 的胶囊体碰撞（防止高速冲撞穿透卡死，并实现丝滑穿人/闪避手感）
	SetPawnCollisionResponse(ECR_Ignore);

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

	// 1. 服务端派发 GameplayCue 同步全端表现 (GC_PerfectDodge 自动复制到所有客户端执行本地蒙太奇与慢动作)
	FGameplayCueParameters CueParams;
	CueParams.Instigator = AvatarActor;
	CueParams.SourceObject = AvatarActor;
	CueParams.Location = AvatarActor->GetActorLocation();
	CueParams.RawMagnitude = 0.2f;         // 慢动作倍率
	CueParams.NormalizedMagnitude = 0.25f; // 慢动作持续时间 (真实秒数)

	ASC->ExecuteGameplayCue(CTags::GameplayCue::Combat::PerfectDodgeCue, CueParams);

	// 2. 服务端切换蒙太奇以同步实际生命周期与 Notify 窗口
	if (PerfectDodgeMontage)
	{
		if (MontageTask)
		{
			MontageTask->OnCompleted.RemoveAll(this);
			MontageTask->OnInterrupted.RemoveAll(this);
			MontageTask->OnCancelled.RemoveAll(this);
			MontageTask->OnBlendOut.RemoveAll(this);
			MontageTask->EndTask();
			MontageTask = nullptr;
		}

		MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
			this,
			NAME_None,
			PerfectDodgeMontage,
			PlayRate,
			CurrentDodgeSectionName
		);

		if (MontageTask)
		{
			MontageTask->OnCompleted.AddDynamic(this, &UCDodge::OnMontageCompleted);
			MontageTask->OnInterrupted.AddDynamic(this, &UCDodge::OnMontageInterrupted);
			MontageTask->OnCancelled.AddDynamic(this, &UCDodge::OnMontageCancelled);
			MontageTask->OnBlendOut.AddDynamic(this, &UCDodge::OnMontageBlendOut);
			MontageTask->ReadyForActivation();
		}
	}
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
	// 闪避结束（无论正常完成、被打断还是被取消），恢复对 Pawn 的阻挡碰撞
	SetPawnCollisionResponse(ECR_Block);

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UCDodge::SetPawnCollisionResponse(ECollisionResponse NewResponse)
{
	if (const FGameplayAbilityActorInfo* ActorInfo = GetCurrentActorInfo())
	{
		if (ACharacter* Character = Cast<ACharacter>(ActorInfo->AvatarActor.Get()))
		{
			if (UCapsuleComponent* Capsule = Character->GetCapsuleComponent())
			{
				Capsule->SetCollisionResponseToChannel(ECC_Pawn, NewResponse);
			}
		}
	}
}

