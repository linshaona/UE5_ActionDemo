// make by linshao

#include "AbilitySystem/Abilities/Player/CDrinkPotionAbility.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystemComponent.h"
#include "Character/CPlayerCharacter.h"
#include "GameplayTags/Tags.h"
#include "Player/CPlayerState.h"

UCDrinkPotionAbility::UCDrinkPotionAbility()
{
	// 喝药互斥：激活期间持有 Status.Drinking，同键连按/换键连喝一律拒绝再激活
	// （BP 子类编辑过容器会整体覆盖 ctor 默认值——CanActivateAbility 硬闸兜底，见下）
	ActivationOwnedTags.AddTag(CTags::Status::Drinking);
	ActivationBlockedTags.AddTag(CTags::Status::Drinking);

	// 服务器单点结算：客户端按键经 TryActivateAbilitiesByTag 的内置 ServerTryActivateAbility RPC
	// 走服务器激活，客户端不跑本 GA 图（药瓶表现走复制 + 蒙太奇复制，瞬发回复无需预测）
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
}

bool UCDrinkPotionAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const ACPlayerState* PlayerState = ActorInfo ? Cast<ACPlayerState>(ActorInfo->OwnerActor.Get()) : nullptr;
	if (!PlayerState || PlayerState->GetPotionCount(PotionType) <= 0)
	{
		return false;
	}

	// 互斥硬闸：Status.Drinking 期间直接拒绝（不依赖容器数据，BP 子类覆盖 ActivationBlockedTags 也不失效）
	if (ActorInfo && ActorInfo->AbilitySystemComponent.IsValid()
		&& ActorInfo->AbilitySystemComponent->HasMatchingGameplayTag(CTags::Status::Drinking))
	{
		return false;
	}

	// 方案A门禁：只有地面普通移动族能喝（待机/跑/走/冲刺），动作类状态一律拒绝
	if (ActorInfo && ActorInfo->AvatarActor.IsValid())
	{
		// 滞空闸（跳跃/坠崖/爆风掀翻）：必须用移动状态查询——跳跃 GA 只有落地前活跃、
		// 坠崖根本没有 GA，ASC 标签不可靠；击飞滞空（IsBeingLaunched 无 Knockdown 锁的
		// 爆风掀翻路径）同样落进这里被拦
		const ACharacter* AvatarChar = Cast<ACharacter>(ActorInfo->AvatarActor.Get());
		if (AvatarChar && AvatarChar->GetCharacterMovement()
			&& AvatarChar->GetCharacterMovement()->IsFalling())
		{
			return false;
		}

		// 动作互斥闸：翻滚/攻击族 ASC 标签直查（不依赖容器，BP 子类编辑也不失效）；
		// 受击硬直(HitReacting)/击飞倒地(Knockdown)/死亡等已由 CBaseAbility 硬闸统一拦截
		const UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
		if (ASC && (ASC->HasMatchingGameplayTag(CTags::Action::State::Dodging)
			|| ASC->HasMatchingGameplayTag(CTags::Action::State::Attacking)
			|| ASC->HasMatchingGameplayTag(CTags::Action::State::HeavyAttacking)
			|| ASC->HasMatchingGameplayTag(CTags::Action::State::WaveAttacking)))
		{
			return false;
		}
	}

	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

void UCDrinkPotionAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                           const FGameplayAbilityActorInfo* ActorInfo,
                                           const FGameplayAbilityActivationInfo ActivationInfo,
                                           const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	ACPlayerCharacter* PlayerChar = Cast<ACPlayerCharacter>(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr);
	if (!PlayerChar || !HasAuthority(&ActivationInfo) || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	bPotionApplied = false;

	// 1. 推送药瓶表现状态（复制到各端 OnRep 应用；先于蒙太奇播放，ANS Begin（伸手帧）时瓶子已就位）
	PlayerChar->SetPotionVisual(BottleMesh, BottleRelativeTransform);

	// 2. 喝药减速（Replicated；CMC GetTargetMaxSpeed 最高优先级，EndAbility 全路径清除）
	PlayerChar->SetDrinkingPotion(true);

	// 3. 蒙太奇未配置兜底：跳过演出直接结算（资产配置缺失不至"按了没反应"）
	if (!MontageToPlay)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Potion] %s 未配置 MontageToPlay，跳过喝药演出直接结算"), *GetNameSafe(this));
		ApplyPotionEffect();
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	// 4. 表现广播：GameplayCue（方案一确诊中）——蒙太奇经 SourceObject 携带，角色 avatar 塞进
	// Instigator/EffectCauser 双兜底（HitReact 同款：cue 管理器 MyTarget 解析失败时 cue 侧回退
	// EffectCauser cast）。若确诊 MyTarget=PlayerState 或客户端收不到事件，此兜底即最终修法。
	{
		FGameplayCueParameters CueParams;
		CueParams.SourceObject = MontageToPlay;
		// 角色 avatar 塞进 Instigator/EffectCauser 双字段（FGameplayCueParameters 是裸成员结构，
		// 直接赋值 TWeakObjectPtr——HitReact 同款兜底数据，cue 侧三级解析用）
		CueParams.Instigator = ActorInfo->OwnerActor.Get();
		CueParams.EffectCauser = PlayerChar;
		GetAbilitySystemComponentFromActorInfo()->ExecuteGameplayCue(CTags::GameplayCue::Combat::DrinkPotion, CueParams);
	}

	// 5. 监听生效帧事件（蒙太奇内 UCNotify_SendGameplayEvent 发出；全端都会发，只有服务器有本 GA 在听）
	WaitApplyEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this,
		CTags::Event::Potion::Apply,
		nullptr,
		true,  // OnlyTriggerOnce：一次喝药只结算一次
		false  // OnlyMatchExact
	);
	if (WaitApplyEventTask)
	{
		WaitApplyEventTask->EventReceived.AddDynamic(this, &ThisClass::OnApplyEventReceived);
		WaitApplyEventTask->ReadyForActivation();
	}

	// 6. 服务器本地播放蒙太奇（仅为拿到完成/打断回调驱动 EndAbility——不复制，远端表现走上面的 cue；
	// 客户端被顶掉蒙太奇时无回调、cue 播完整段但生效帧事件未发=不结算，表现差异可接受）
	MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this,
		NAME_None,
		MontageToPlay,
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

void UCDrinkPotionAbility::OnApplyEventReceived(FGameplayEventData Payload)
{
	ApplyPotionEffect();
}

void UCDrinkPotionAbility::ApplyPotionEffect()
{
	if (bPotionApplied)
	{
		return;
	}
	bPotionApplied = true;

	ACPlayerState* PlayerState = Cast<ACPlayerState>(GetOwningActorFromActorInfo());
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!PlayerState || !ASC || !HealEffectClass)
	{
		return;
	}

	// 生效帧复查库存，扣一瓶后应用回复 GE，并全端广播回复光效（RawMagnitude: 1=HP, 2=BP）。
	const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(HealEffectClass, 1.0f);
	if (SpecHandle.IsValid() && PlayerState->ConsumePotion(PotionType))
	{
		ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());

		FGameplayCueParameters HealCueParams;
		HealCueParams.RawMagnitude = (PotionType == EPotionType::HP) ? 1.0f : 2.0f;
		HealCueParams.Instigator = PlayerState;
		HealCueParams.EffectCauser = GetAvatarActorFromActorInfo();
		ASC->ExecuteGameplayCue(CTags::GameplayCue::Combat::DrinkPotion, HealCueParams);
	}
}

void UCDrinkPotionAbility::EndAbility(const FGameplayAbilitySpecHandle Handle,
                                     const FGameplayAbilityActorInfo* ActorInfo,
                                     const FGameplayAbilityActivationInfo ActivationInfo,
                                     bool bReplicateEndAbility,
                                     bool bWasCancelled)
{
	// 清喝药减速（全路径：喝完/被打断/被取消/死亡取消——GA_Dead 取消全部技能也走这里）
	if (ACPlayerCharacter* PlayerChar = Cast<ACPlayerCharacter>(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr))
	{
		PlayerChar->SetDrinkingPotion(false);
	}

	if (WaitApplyEventTask)
	{
		WaitApplyEventTask->EndTask();
		WaitApplyEventTask = nullptr;
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UCDrinkPotionAbility::OnMontageCompleted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UCDrinkPotionAbility::OnMontageInterrupted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UCDrinkPotionAbility::OnMontageCancelled()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UCDrinkPotionAbility::OnMontageBlendOut()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
