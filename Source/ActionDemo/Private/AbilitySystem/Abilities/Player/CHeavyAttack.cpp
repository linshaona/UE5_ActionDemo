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
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTags/Tags.h"
#include "Damage/CCombatDamageLibrary.h"
#include "Utils/CGameFunctionLibrary.h"

UCHeavyAttack::UCHeavyAttack()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	ReplicationPolicy = EGameplayAbilityReplicationPolicy::ReplicateYes;

	ReleaseEventTag = CTags::Input::State::Complete;
	HitEventTag = CTags::Event::Combat::Hit;

	FGameplayTagContainer Tags;
	Tags.AddTag(CTags::Input::HeavyAttack);
	SetAssetTags(Tags);

	// 蓄力重攻击激活期间赋予角色 HeavyAttacking 与 Attacking 状态标签
	ActivationOwnedTags.AddTag(CTags::Action::State::HeavyAttacking);
	ActivationOwnedTags.AddTag(CTags::Action::State::Attacking);
}

void UCHeavyAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                    const FGameplayAbilityActorInfo* ActorInfo,
                                    const FGameplayAbilityActivationInfo ActivationInfo,
                                    const FGameplayEventData* TriggerEventData)
{
	bCancelledByDodge = false;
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

	// 注入 Motion Warping 起手目标（朝向转向与突进吸附）
	if (bEnableCombatMotionWarping)
	{
		UCGameFunctionLibrary::UpdateCombatMotionWarpTarget(
			PlayerCharacter,
			WarpTargetName,
			MaxWarpDistance,
			WarpTargetOffsetDistance
		);
	}

	bIsCharging = true;
	bLastAttackFullyCharged = false;
	LastReleaseChargeRatio = 0.0f;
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

		// 4. 给自己施加持续充能 GE (Infinite, Period=0.05s)
		if (ChargingStateGEClass)
		{
			FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(ChargingStateGEClass);
			if (SpecHandle.IsValid())
			{
				ChargingGEHandle = ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, SpecHandle);
			}
		}

		// 5. 蓄力期间持续消耗体力 (与冲刺同款：Infinite 周期 GE，出招/结束时移除)
		if (StaminaCostGEClass)
		{
			FGameplayEffectContextHandle ContextHandle = ASC->MakeEffectContext();
			ContextHandle.AddSourceObject(this);
			FGameplayEffectSpecHandle StaminaSpec = ASC->MakeOutgoingSpec(StaminaCostGEClass, GetAbilityLevel(), ContextHandle);
			if (StaminaSpec.IsValid())
			{
				StaminaCostGEHandle = ASC->ApplyGameplayEffectSpecToSelf(*StaminaSpec.Data.Get());
			}
		}

		// 6. 监听体力属性变化：蓄力期间体力耗尽 → 强制未蓄满出招（与冲刺的体力管理对齐）
		StaminaChangedDelegateHandle = ASC->GetGameplayAttributeValueChangeDelegate(
			UCPlayerAttributeSet::GetStaminaAttribute()
		).AddUObject(this, &UCHeavyAttack::OnStaminaChanged);
	}

	// 理论上距离满蓄还需要蓄力多久
	const float EnergyNeeded = FMath::Max(EffectiveMaxEnergy - InitialEnergy, 0.0f);
	const float TimeToFullCharge = (EffectiveGainRate > 0.0f) ? (EnergyNeeded / EffectiveGainRate) : 0.0f;

	// UE_LOG(LogTemp, Log, TEXT("[%s] HeavyAttack Started. InitialEnergy: %.1f, MaxEnergy: %.1f, TimeToFull: %.2f s"),
		//*GetNameSafe(PlayerCharacter), InitialEnergy, EffectiveMaxEnergy, TimeToFullCharge);

	// 6. 播放单蒙太奇 (Start -> 自动进入 Loop 循环)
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

	// 7. 监听松键 GameplayEvent 事件 (替代原有的 WaitInputRelease)
	WaitReleaseEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ReleaseEventTag);
	if (WaitReleaseEventTask)
	{
		WaitReleaseEventTask->EventReceived.AddDynamic(this, &ThisClass::OnReleaseEventReceived);
		WaitReleaseEventTask->ReadyForActivation();
	}

	// 8. 监听攻击命中事件 (由 UCBaseAttackTraceWindow 发送，支持多段伤害)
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

	// 9. 监听满蓄力超时自动触发出招，并启动蓄力聚气粒子与循环音效（预测端本地即时播，权威端 Multicast 给主机与队友）
	ClearChargingLoopVFX(ActorInfo, &ActivationInfo);
	if (TimeToFullCharge > 0.0f)
	{
		if (ChargingLoopVFX || ChargingLoopSound)
		{
			bHeavyChargeFXActive = true;
			if (HasAuthority(&ActivationInfo))
			{
				PlayerCharacter->MulticastStartHeavyChargeFX(ChargingLoopVFX, ChargingLoopSound, ChargeVFXSocketName);
			}
			else
			{
				PlayerCharacter->PlayHeavyChargeLoopFXLocal(ChargingLoopVFX, ChargingLoopSound, ChargeVFXSocketName);
			}
		}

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

void UCHeavyAttack::RemoveChargingGE()
{
	if (ChargingGEHandle.IsValid())
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			ASC->RemoveActiveGameplayEffect(ChargingGEHandle);
		}
		ChargingGEHandle.Invalidate();
	}
}

void UCHeavyAttack::RemoveStaminaCostGE()
{
	if (StaminaCostGEHandle.IsValid())
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			ASC->RemoveActiveGameplayEffect(StaminaCostGEHandle);
		}
		StaminaCostGEHandle.Invalidate();
	}
}

void UCHeavyAttack::ClearChargingLoopVFX(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo* ActivationInfo)
{
	if (!bHeavyChargeFXActive)
	{
		return;
	}
	bHeavyChargeFXActive = false;

	const FGameplayAbilityActorInfo* ResolvedActorInfo = ActorInfo ? ActorInfo : CurrentActorInfo;
	const FGameplayAbilityActivationInfo* ResolvedActivationInfo = ActivationInfo ? ActivationInfo : &CurrentActivationInfo;
	ACPlayerCharacter* PlayerChar = ResolvedActorInfo ? Cast<ACPlayerCharacter>(ResolvedActorInfo->AvatarActor.Get()) : nullptr;
	if (!PlayerChar)
	{
		return;
	}

	if (ResolvedActivationInfo && HasAuthority(ResolvedActivationInfo))
	{
		PlayerChar->MulticastStopHeavyChargeFX();
	}
	else
	{
		PlayerChar->StopHeavyChargeLoopFXLocal();
	}
}

bool UCHeavyAttack::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags))
	{
		return false;
	}

	// 体力为 0 时不能起手蓄力（与冲刺的 CheckCost 对齐）
	if (ActorInfo && ActorInfo->AbilitySystemComponent.IsValid())
	{
		bool bFound = false;
		const float CurrentStamina = ActorInfo->AbilitySystemComponent->GetGameplayAttributeValue(UCPlayerAttributeSet::GetStaminaAttribute(), bFound);
		if (bFound && CurrentStamina <= 0.0f)
		{
			return false;
		}
	}

	return true;
}

void UCHeavyAttack::OnStaminaChanged(const FOnAttributeChangeData& ChangeData)
{
	// 蓄力期间体力耗尽：强制按未蓄满出招（bIsCharging 防止与松手/满蓄自动出招重入）
	if (ChangeData.NewValue <= 0.0f && bIsCharging)
	{
		ReleaseAttack(false);
	}
}

void UCHeavyAttack::OnHitEventReceived(FGameplayEventData Payload)
{
	// 只结算"自己打出去"的命中：伤害库第 5 步派发给受击者的同 tag 事件（Target=自己）忽略，
	// 防御攻击 GA 存活期间受击事件构成自伤循环（敌人侧 UCEnemyNormalAttack 已踩坑，同源防御）
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Avatar || Payload.Target.Get() == Avatar) return;
	if (Payload.Instigator.Get() != Avatar) return;
	OnAttackHit(Payload);
}

void UCHeavyAttack::OnAttackHit_Implementation(const FGameplayEventData& Payload)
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
	// 满蓄固定倍率；未蓄满按松手瞬间的能量完成度在 [未蓄满倍率, 满蓄倍率] 间线性插值
	// （快速点按 ≈ UnchargedDamageMultiplier，不会出现趋零伤害；受击等级保持满蓄/未满二档不变）
	DamageParams.ChargeMultiplier = bLastAttackFullyCharged
		? FullyChargedDamageMultiplier
		: FMath::Lerp(UnchargedDamageMultiplier, FullyChargedDamageMultiplier, LastReleaseChargeRatio);
	DamageParams.PoiseDamage = PoiseDamage;
	DamageParams.HitStopDuration = HitStopDuration;
	DamageParams.HitReaction = bLastAttackFullyCharged ? FullyChargedHitReaction : UnchargedHitReaction;
	DamageParams.KnockupTier = KnockupTier;
	DamageParams.DamageEffectClass = DamageEffectClass;

	UCCombatDamageLibrary::ApplyDamageEffect(DamageParams);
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
	if (!bIsCharging) return;
	bIsCharging = false;
	bLastAttackFullyCharged = bIsFullyCharged;

	// 1. 立即移除持续充能与扣体力 GE，停止蓄力循环特效；若满蓄则触发闪光/音效提示
	RemoveChargingGE();
	RemoveStaminaCostGE();
	ClearChargingLoopVFX();

	if (bIsFullyCharged && (MaxChargeFlashVFX || MaxChargeSound))
	{
		if (ACPlayerCharacter* PlayerChar = Cast<ACPlayerCharacter>(GetAvatarActorFromActorInfo()))
		{
			if (HasAuthority(&CurrentActivationInfo))
			{
				PlayerChar->MulticastPlayHeavyMaxChargeFX(MaxChargeFlashVFX, MaxChargeSound, ChargeVFXSocketName);
			}
			else
			{
				PlayerChar->PlayHeavyMaxChargeFXLocal(MaxChargeFlashVFX, MaxChargeSound, ChargeVFXSocketName);
			}
		}
	}

	if (WaitReleaseEventTask) WaitReleaseEventTask->EndTask();
	if (MaxChargeDelayTask) MaxChargeDelayTask->EndTask();

	// 2. 读取当前实际累加的能量及计算百分比
	float CurrentEnergy = 0.0f;
	if (const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		if (const UCPlayerAttributeSet* AttrSet = ASC->GetSet<UCPlayerAttributeSet>())
		{
			CurrentEnergy = AttrSet->GetChargeEnergy();
		}
	}

	if (bIsFullyCharged)
	{
		CurrentEnergy = EffectiveMaxEnergy;
	}

	const float ChargeRatio = (EffectiveMaxEnergy > 0.0f) ? FMath::Clamp(CurrentEnergy / EffectiveMaxEnergy, 0.0f, 1.0f) : 0.0f;

	// 记录本次松手的蓄力完成度，供 OnAttackHit 未蓄满时按能量比例连续插值伤害倍率
	LastReleaseChargeRatio = ChargeRatio;

	// UE_LOG(LogTemp, Log, TEXT("[HeavyAttack] ReleaseAttack. FullyCharged: %s, Energy: %.1f / %.1f (Ratio: %.2f)"),
	//	bIsFullyCharged ? TEXT("True") : TEXT("False"), CurrentEnergy, EffectiveMaxEnergy, ChargeRatio);

	// 3. 调用伤害修正预留接口
	ApplyDamageModifier(CurrentEnergy, EffectiveMaxEnergy, ChargeRatio, bIsFullyCharged);

	// 4. 能量扣除与清空结算 (无论满蓄与否，出招后均消耗/清空蓄力能量)：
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

	// 5. 单蒙太奇 Section 跳转：未蓄满跳 End_Normal，满蓄跳 End
	// 出招瞬间重新根据当前的摇杆输入或锁定目标刷新一次 Warp 目标，支持蓄力中途调整最终出招方向
	if (bEnableCombatMotionWarping)
	{
		if (ACPlayerCharacter* PlayerCharacter = Cast<ACPlayerCharacter>(GetAvatarActorFromActorInfo()))
		{
			UCGameFunctionLibrary::UpdateCombatMotionWarpTarget(
				PlayerCharacter,
				WarpTargetName,
				MaxWarpDistance,
				WarpTargetOffsetDistance
			);
		}
	}

	const FName TargetSection = bIsFullyCharged ? FullyChargedEndSectionName : NormalEndSectionName;
	MontageJumpToSection(TargetSection);
}

void UCHeavyAttack::ApplyDamageModifier_Implementation(float CurrentEnergy, float MaxEnergy, float ChargeRatio, bool bIsFullyCharged)
{
	// 预留接口：蓝图或派生类可覆写做额外效果
}

void UCHeavyAttack::CancelFromDodge()
{
	if (IsActive() && CanBeCanceled())
	{
		bCancelledByDodge = true;
		// 翻滚在预测客户端和服务器各自执行。普通取消 RPC 不携带翻滚原因。
		CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, false);
	}
}

void UCHeavyAttack::EndAbility(const FGameplayAbilitySpecHandle Handle,
                               const FGameplayAbilityActorInfo* ActorInfo,
                               const FGameplayAbilityActivationInfo ActivationInfo,
                               bool bReplicateEndAbility,
                               bool bWasCancelled)
{
	const bool bWasCharging = bIsCharging;
	bIsCharging = false;

	// 确保充能、扣体力 GE 与蓄力循环特效一定被清理
	RemoveChargingGE();
	RemoveStaminaCostGE();
	ClearChargingLoopVFX(ActorInfo, &ActivationInfo);

	// 解除体力属性监听
	if (StaminaChangedDelegateHandle.IsValid() && ActorInfo && ActorInfo->AbilitySystemComponent.IsValid())
	{
		ActorInfo->AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(
			UCPlayerAttributeSet::GetStaminaAttribute()
		).Remove(StaminaChangedDelegateHandle);
		StaminaChangedDelegateHandle.Reset();
	}

	// 翻滚打断蓄力时保留已攒能量；出招时的消耗由 ReleaseAttack 结算。
	if (bWasCharging && !bCancelledByDodge)
	{
		if (UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr)
		{
			if (ConsumeEnergyGEClass)
			{
				FGameplayEffectContextHandle Context = ASC->MakeEffectContext();
				Context.AddInstigator(ActorInfo->AvatarActor.Get(), ActorInfo->AvatarActor.Get());
				ASC->ApplyGameplayEffectToSelf(ConsumeEnergyGEClass->GetDefaultObject<UGameplayEffect>(), 1.0f, Context);
			}
			else if (HasAuthority(&ActivationInfo))
			{
				ASC->SetNumericAttributeBase(UCPlayerAttributeSet::GetChargeEnergyAttribute(), 0.0f);
			}
		}
	}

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

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility && !bCancelledByDodge, bWasCancelled);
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
