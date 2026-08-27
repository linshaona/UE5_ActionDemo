// make by linshao

#include "AbilitySystem/Abilities/Player/CWaveAttack.h"
#include "Character/CPlayerCharacter.h"
#include "Components/CCombatComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/CPlayerAttributeSet.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Gameobjects/CSwrdWaveActor.h"
#include "Damage/CCombatDamageLibrary.h"
#include "GameplayTags/Tags.h"
#include "Utils/CGameFunctionLibrary.h"
#include "Utils/CDebugActor.h"
#include "Animation/AnimInstance.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"

UCWaveAttack::UCWaveAttack()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
	bRetriggerInstancedAbility = true;

	HitEventTag = CTags::Event::Combat::Hit;
	CooldownTag = CTags::Cooldown::WaveAttack;

	// 激活期间赋予角色 WaveAttacking 与 Attacking 状态标签，用于连段窗口判定及打断逻辑
	ActivationOwnedTags.AddTag(CTags::Action::State::WaveAttacking);
	ActivationOwnedTags.AddTag(CTags::Action::State::Attacking);
}

const FGameplayTagContainer* UCWaveAttack::GetCooldownTags() const
{
	static FGameplayTagContainer CooldownTags;
	CooldownTags.Reset();
	if (CooldownTag.IsValid())
	{
		CooldownTags.AddTag(CooldownTag);
	}
	return &CooldownTags;
}

void UCWaveAttack::ApplyCooldown(const FGameplayAbilitySpecHandle Handle,
                                 const FGameplayAbilityActorInfo* ActorInfo,
                                 const FGameplayAbilityActivationInfo ActivationInfo) const
{
	UGameplayEffect* CooldownGE = CustomCooldownGEClass ? CustomCooldownGEClass->GetDefaultObject<UGameplayEffect>() : GetCooldownGameplayEffect();
	if (!CooldownGE) return;

	float FinalCooldown = BaseCooldown;
	if (AttackConfigs.IsValidIndex(CurrentExecutingIndex))
	{
		FinalCooldown += AttackConfigs[CurrentExecutingIndex].ExtraCooldown;
	}

	if (FinalCooldown > 0.0f)
	{
		FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(CooldownGE->GetClass(), GetAbilityLevel());
		if (SpecHandle.IsValid())
		{
			SpecHandle.Data->SetSetByCallerMagnitude(CTags::Data::Cooldown::Duration, FinalCooldown);
			ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, SpecHandle);
		}
	}
}

void UCWaveAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                   const FGameplayAbilityActorInfo* ActorInfo,
                                   const FGameplayAbilityActivationInfo ActivationInfo,
                                   const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	ACPlayerCharacter* PlayerCharacter = Cast<ACPlayerCharacter>(GetAvatarActorFromActorInfo());
	if (!PlayerCharacter)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UCCombatComponent* CombatComp = PlayerCharacter->GetCombatComponent();
	if (!CombatComp)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("[%s] ActivateAbility: ENTER - MontageTask=%d, InWindow=%d, ComboIdx=%d, Buffered=%d"),
		*GetNameSafe(PlayerCharacter), MontageTask != nullptr, CombatComp->IsInWaveComboWindow(), CombatComp->GetWaveComboIndex(), CombatComp->HasBufferedWaveAttack());

	// 1. 清空并关闭连段保留计时器
	CombatComp->ClearWaveComboKeepTimer();
	CombatComp->OnWaveComboWindowEnd();
	CombatComp->SetHasBufferedWaveAttack(false);

	// 2. 获取当前执行的连招段数 (0 ~ 3)
	CurrentExecutingIndex = CombatComp->GetWaveComboIndex();
	const int32 MaxConfigs = AttackConfigs.Num();
	if (CurrentExecutingIndex < 0 || (MaxConfigs > 0 && CurrentExecutingIndex >= MaxConfigs) || CurrentExecutingIndex >= 4)
	{
		CurrentExecutingIndex = 0;
		CombatComp->SetWaveComboIndex(0);
	}

	// 3. 推进下一段连招索引 (为连段窗口输入提前做好准备)
	CombatComp->AdvanceWaveComboIndex();

	// 4. 重置武器扫掠检测状态（清空命中列表，防止上一段命中过的敌人由于去重在下一段不触发伤害）
	CombatComp->ResetWeaponTraceState();

	// 5. 解析并获取当前段数的蒙太奇与 Section
	FWaveAttackStepConfig ResolvedConfig;
	if (AttackConfigs.IsValidIndex(CurrentExecutingIndex))
	{
		ResolvedConfig = AttackConfigs[CurrentExecutingIndex];
	}

	UAnimMontage* MontageToPlay = ResolvedConfig.AttackMontage ? ResolvedConfig.AttackMontage.Get() : SharedAttackMontage.Get();
	FName SectionToPlay = ResolvedConfig.SectionName;

	if (MontageToPlay && SectionToPlay.IsNone())
	{
		// 若未指定 Section 名称，且采用单蒙太奇，自动按段数默认匹配 "0", "1", "2", "3"
		const FName DefaultSection = FName(*FString::FromInt(CurrentExecutingIndex));
		if (MontageToPlay->IsValidSectionName(DefaultSection))
		{
			SectionToPlay = DefaultSection;
		}
	}

	if (!MontageToPlay)
	{
		// UE_LOG(LogTemp, Warning, TEXT("[%s] UCWaveAttack: No valid Montage configured for step %d!"), *GetNameSafe(PlayerCharacter), CurrentExecutingIndex);
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 6. 施加动态冷却时间：仅当执行到最后一段终结技时才施加（打满4段进大CD）
	const bool bIsFinalStep = (CurrentExecutingIndex >= 3) || (AttackConfigs.Num() > 0 && CurrentExecutingIndex >= AttackConfigs.Num() - 1);
	if (bIsFinalStep)
	{
		ApplyCooldown(Handle, ActorInfo, ActivationInfo);
	}

	// 7. 注入 Motion Warping 目标 (朝向转向与吸附突进)
	if (bEnableCombatMotionWarping)
	{
		UCGameFunctionLibrary::UpdateCombatMotionWarpTarget(
			PlayerCharacter,
			WarpTargetName,
			MaxWarpDistance
		);
	}

	// 8. 监听攻击命中事件 (由 UCAttackTraceWindow 发送，支持多段多目标扫掠)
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

	// 9. 监听连招输入事件 (由 CombatComponent 发送，驱动在当前 GA 内平滑跳转下一段 Section)
	WaitComboEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this,
		CTags::Input::WaveAttack,
		nullptr,
		false, // 重复触发
		false
	);
	if (WaitComboEventTask)
	{
		WaitComboEventTask->EventReceived.AddDynamic(this, &ThisClass::OnComboInputReceived);
		WaitComboEventTask->ReadyForActivation();
	}

	// 10. 监听剑气生成事件 (由 AnimNotify 发送 CTags::Event::Combat::SpawnSwordWave 触发)
	WaitSpawnSwordWaveTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this,
		CTags::Event::Combat::SpawnSwordWave,
		nullptr,
		false,
		false
	);
	if (WaitSpawnSwordWaveTask)
	{
		WaitSpawnSwordWaveTask->EventReceived.AddDynamic(this, &ThisClass::OnSpawnSwordWaveEventReceived);
		WaitSpawnSwordWaveTask->ReadyForActivation();
	}

	// 11. 播放本段攻击蒙太奇与 Section
	MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this,
		NAME_None,
		MontageToPlay,
		ResolvedConfig.PlayRate,
		SectionToPlay
	);

	if (!MontageTask)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnMontageCompleted);
	MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnMontageInterrupted);
	MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnMontageCancelled);
	// 注意：故意不监听 OnBlendOut —— BlendOut 只是动画收尾融合阶段，动画并未真正结束。
	// 若在此结束技能会立刻摘掉 Attacking/WaveAttacking 状态标签，导致收尾期间的按键
	// 绕过预输入缓冲直接重新激活下一段（表现为上一刀没挥完就接下一刀）。
	MontageTask->ReadyForActivation();

	// UE_LOG(LogTemp, Log, TEXT("[%s] WaveAttack Step %d Started (Montage: %s, Section: %s, Next Combo: %d)."),
		//*GetNameSafe(PlayerCharacter), CurrentExecutingIndex, *GetNameSafe(MontageToPlay), *SectionToPlay.ToString(), CombatComp->GetWaveComboIndex());
}

void UCWaveAttack::OnComboInputReceived(FGameplayEventData Payload)
{
	JumpToNextStep();
}

void UCWaveAttack::JumpToNextStep()
{
	ACPlayerCharacter* PlayerCharacter = Cast<ACPlayerCharacter>(GetAvatarActorFromActorInfo());
	if (!PlayerCharacter) return;

	UCCombatComponent* CombatComp = PlayerCharacter->GetCombatComponent();
	if (!CombatComp) return;

	// 第二道防线（防跳招）：仅当当前确实处于连招窗口时才允许切段。
	// 过滤在窗口外到达的迟到的/重复的连招事件，防止快速连点时上一段尚未播完就被强制跳段。
	if (!CombatComp->IsInWaveComboWindow())
	{
		UE_LOG(LogTemp, Warning, TEXT("[%s] JumpToNextStep: BLOCKED - not in window (ComboIdx=%d)"), *GetNameSafe(PlayerCharacter), CombatComp->GetWaveComboIndex());
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("[%s] JumpToNextStep: EXECUTING - InWindow=true, ComboIdx=%d, CurrentStep=%d"), *GetNameSafe(PlayerCharacter), CombatComp->GetWaveComboIndex(), CurrentExecutingIndex);

	// 切段瞬间立即关闭当前连招窗口与清空预输入，避免连击在同1帧/短时间内重复触发下一段
	CombatComp->OnWaveComboWindowEnd();
	CombatComp->SetHasBufferedWaveAttack(false);
	CombatComp->ClearWaveComboKeepTimer();

	// 1. 读取并校验当前的连招段数
	CurrentExecutingIndex = CombatComp->GetWaveComboIndex();
	const int32 MaxConfigs = AttackConfigs.Num();
	if (CurrentExecutingIndex < 0 || (MaxConfigs > 0 && CurrentExecutingIndex >= MaxConfigs) || CurrentExecutingIndex >= 4)
	{
		CurrentExecutingIndex = 0;
		CombatComp->SetWaveComboIndex(0);
	}

	// 2. 推进下一段连招索引
	CombatComp->AdvanceWaveComboIndex();

	// 3. 重置武器扫掠检测状态（清空命中列表，防止上一段命中过的敌人由于去重在下一段不触发伤害）
	CombatComp->ResetWeaponTraceState();

	// 4. 解析目标段数的蒙太奇与 Section
	FWaveAttackStepConfig ResolvedConfig;
	if (AttackConfigs.IsValidIndex(CurrentExecutingIndex))
	{
		ResolvedConfig = AttackConfigs[CurrentExecutingIndex];
	}

	UAnimMontage* MontageToPlay = ResolvedConfig.AttackMontage ? ResolvedConfig.AttackMontage.Get() : SharedAttackMontage.Get();
	FName SectionToPlay = ResolvedConfig.SectionName;

	if (MontageToPlay && SectionToPlay.IsNone())
	{
		const FName DefaultSection = FName(*FString::FromInt(CurrentExecutingIndex));
		if (MontageToPlay->IsValidSectionName(DefaultSection))
		{
			SectionToPlay = DefaultSection;
		}
	}

	if (!MontageToPlay)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	// 5. 施加动态冷却时间：仅当执行到最后一段终结技时才施加（打满4段进大CD）
	const bool bIsFinalStep = (CurrentExecutingIndex >= 3) || (AttackConfigs.Num() > 0 && CurrentExecutingIndex >= AttackConfigs.Num() - 1);
	if (bIsFinalStep)
	{
		ApplyCooldown(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo);
	}

	// 6. 更新下一段的 Motion Warping
	if (bEnableCombatMotionWarping)
	{
		UCGameFunctionLibrary::UpdateCombatMotionWarpTarget(
			PlayerCharacter,
			WarpTargetName,
			MaxWarpDistance
		);
	}

	// 7. 若当前正在播放同一个蒙太奇，直接 JumpToSection
	UAnimInstance* AnimInstance = PlayerCharacter->GetMesh() ? PlayerCharacter->GetMesh()->GetAnimInstance() : nullptr;
	if (AnimInstance && AnimInstance->Montage_IsPlaying(MontageToPlay) && !SectionToPlay.IsNone())
	{
		MontageJumpToSection(SectionToPlay);
		if (ResolvedConfig.PlayRate > 0.0f)
		{
			AnimInstance->Montage_SetPlayRate(MontageToPlay, ResolvedConfig.PlayRate);
		}
	}
	else
	{
		// 若使用的是不同蒙太奇，切换播放
		if (MontageTask)
		{
			MontageTask->EndTask();
		}
		MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
			this,
			NAME_None,
			MontageToPlay,
			ResolvedConfig.PlayRate,
			SectionToPlay
		);
		if (MontageTask)
		{
			MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnMontageCompleted);
			MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnMontageInterrupted);
			MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnMontageCancelled);
			// 同 ActivateAbility：不监听 OnBlendOut，避免收尾融合阶段提前结束技能
			MontageTask->ReadyForActivation();
		}
	}

	// UE_LOG(LogTemp, Log, TEXT("[%s] JumpToNextStep Executed: Step %d (Montage: %s, Section: %s, Next Combo: %d)"),
		//*GetNameSafe(PlayerCharacter), CurrentExecutingIndex, *GetNameSafe(MontageToPlay), *SectionToPlay.ToString(), CombatComp->GetWaveComboIndex());
}

void UCWaveAttack::OnHitEventReceived(FGameplayEventData Payload)
{
	OnAttackHit(Payload);
}

void UCWaveAttack::OnAttackHit_Implementation(const FGameplayEventData& Payload)
{
	AActor* TargetActor = const_cast<AActor*>(Payload.Target.Get());
	if (!TargetActor) return;

	FWaveAttackStepConfig CurrentConfig;
	if (AttackConfigs.IsValidIndex(CurrentExecutingIndex))
	{
		CurrentConfig = AttackConfigs[CurrentExecutingIndex];
	}

	// 组装通用伤害参数包，移交 UCCombatDamageLibrary 进行统一计算与打击反馈分发
	FCDamageEffectParams DamageParams;
	DamageParams.SourceActor = GetAvatarActorFromActorInfo();
	DamageParams.TargetActor = TargetActor;

	if (const FHitResult* Hit = Payload.ContextHandle.GetHitResult())
	{
		DamageParams.HitResult = *Hit;
	}

	DamageParams.BaseDamage = CurrentConfig.BaseDamage;
	DamageParams.ChargeMultiplier = 1.0f;
	DamageParams.PoiseDamage = CurrentConfig.PoiseDamage;
	DamageParams.HitStopDuration = CurrentConfig.HitStopDuration;
	DamageParams.HitReaction = CurrentConfig.HitReactionLevel;
	DamageParams.DamageEffectClass = DamageEffectClass;

	UCCombatDamageLibrary::ApplyDamageEffect(DamageParams);

	// 近战扫掠斩击命中回能 (若配置了 MeleeEnergyRestoreAmount > 0)
	if (CurrentConfig.MeleeEnergyRestoreAmount > 0.0f)
	{
		if (UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo())
		{
			if (SourceASC->GetOwnerActor() && SourceASC->GetOwnerActor()->HasAuthority())
			{
				const float CurEnergy = SourceASC->GetNumericAttribute(UCPlayerAttributeSet::GetChargeEnergyAttribute());
				const float MaxEnergy = SourceASC->GetNumericAttribute(UCPlayerAttributeSet::GetMaxChargeEnergyAttribute());
				const float EffectiveMax = (MaxEnergy > 0.0f) ? MaxEnergy : 100.0f;
				const float NewEnergy = FMath::Clamp(CurEnergy + CurrentConfig.MeleeEnergyRestoreAmount, 0.0f, EffectiveMax);
				SourceASC->SetNumericAttributeBase(UCPlayerAttributeSet::GetChargeEnergyAttribute(), NewEnergy);
				// UE_LOG(LogTemp, Log, TEXT("[%s] Melee Hit Restore Energy: +%.1f (%.1f -> %.1f)"),
					//*GetNameSafe(GetAvatarActorFromActorInfo()), CurrentConfig.MeleeEnergyRestoreAmount, CurEnergy, NewEnergy);
			}
		}
	}
}

void UCWaveAttack::EndAbility(const FGameplayAbilitySpecHandle Handle,
                              const FGameplayAbilityActorInfo* ActorInfo,
                              const FGameplayAbilityActivationInfo ActivationInfo,
                              bool bReplicateEndAbility,
                              bool bWasCancelled)
{
	if (WaitHitEventTask)
	{
		WaitHitEventTask->EndTask();
	}

	if (WaitComboEventTask)
	{
		WaitComboEventTask->EndTask();
	}

	if (WaitSpawnSwordWaveTask)
	{
		WaitSpawnSwordWaveTask->EndTask();
	}

	// 无论正常结束还是被闪避/受击打断，只要技能结束，均启动 1.5s 连段保留计时器
	// 玩家在保留时间内再次输入攻击，将从下一段连段开始执行！
	if (ACPlayerCharacter* PC = Cast<ACPlayerCharacter>(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr))
	{
		if (UCCombatComponent* CombatComp = PC->GetCombatComponent())
		{
			// 退出窗口状态
			CombatComp->OnWaveComboWindowEnd();
			// 开启 1.5s 连段保留倒计时
			CombatComp->StartWaveComboKeepTimer();
		}
	}

	if (bWasCancelled)
	{
		MontageStop();
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);

	// 正常播完结束时，若收尾阶段（原 BlendOut 期间）仍有预输入缓存，立即衔接下一段，保证快速连点不丢输入。
	// 注意：必须在 Super::EndAbility 之后执行——此时本 GA 已完全结束，
	// TryActivateAbilitiesByTag 走全新激活流程，不会触发 bRetriggerInstancedAbility 的重入问题；
	// 且被闪避/受击打断 (bWasCancelled = true) 时绝不自动衔接。
	if (!bWasCancelled)
	{
		if (ACPlayerCharacter* PC = Cast<ACPlayerCharacter>(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr))
		{
			if (UCCombatComponent* CombatComp = PC->GetCombatComponent())
			{
				if (CombatComp->HasBufferedWaveAttack())
				{
					CombatComp->TriggerWaveAttack();
				}
			}
		}
	}
}

void UCWaveAttack::OnMontageCompleted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UCWaveAttack::OnMontageInterrupted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UCWaveAttack::OnMontageCancelled()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UCWaveAttack::OnSpawnSwordWaveEventReceived(FGameplayEventData Payload)
{
	SpawnSwordWave();
}

void UCWaveAttack::SpawnSwordWave()
{
	FWaveAttackStepConfig CurrentConfig;
	if (AttackConfigs.IsValidIndex(CurrentExecutingIndex))
	{
		CurrentConfig = AttackConfigs[CurrentExecutingIndex];
	}

	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	if (!AvatarActor)
	{
		// UE_LOG(LogTemp, Warning, TEXT("UCWaveAttack::SpawnSwordWave failed: AvatarActor is null!"));
		return;
	}

	if (!CurrentConfig.bSpawnSwordWave)
	{
		// UE_LOG(LogTemp, Warning, TEXT("[%s] UCWaveAttack: Step %d has bSpawnSwordWave = false! Please check GA_WaveAttack AttackConfigs."),
			//*GetNameSafe(AvatarActor), CurrentExecutingIndex);
		return;
	}

	if (!CurrentConfig.SwordWaveClass)
	{
		// UE_LOG(LogTemp, Warning, TEXT("[%s] UCWaveAttack: Step %d SwordWaveClass is None! Please configure SwordWaveClass (e.g. BP_Wave / BP_SwrdWaveActor) in GA_WaveAttack."),
			//*GetNameSafe(AvatarActor), CurrentExecutingIndex);
		return;
	}

	if (!AvatarActor->HasAuthority())
	{
		// 权威端生成弹道
		return;
	}

	UWorld* World = AvatarActor->GetWorld();
	if (!World) return;

	// 计算剑气生成位置与朝向
	FVector SpawnLocation;
	FRotator SpawnRotation = AvatarActor->GetActorRotation();

	bool bUsedSocket = false;
	if (!CurrentConfig.SwordWaveSocketName.IsNone())
	{
		if (USkeletalMeshComponent* Mesh = AvatarActor->FindComponentByClass<USkeletalMeshComponent>())
		{
			if (Mesh->DoesSocketExist(CurrentConfig.SwordWaveSocketName))
			{
				SpawnLocation = Mesh->GetSocketLocation(CurrentConfig.SwordWaveSocketName);
				SpawnRotation = Mesh->GetSocketRotation(CurrentConfig.SwordWaveSocketName);
				bUsedSocket = true;
			}
		}
	}

	if (!bUsedSocket)
	{
		const FVector Forward = AvatarActor->GetActorForwardVector();
		const FVector Right = AvatarActor->GetActorRightVector();
		const FVector Up = AvatarActor->GetActorUpVector();
		SpawnLocation = AvatarActor->GetActorLocation()
			+ Forward * CurrentConfig.SwordWaveSpawnOffset.X
			+ Right * CurrentConfig.SwordWaveSpawnOffset.Y
			+ Up * CurrentConfig.SwordWaveSpawnOffset.Z;
	}

	// 绘制生成时的 Debug 立方体形状与朝向箭头 (自身配置开启 或 ACDebugActor 统一开启)
	const bool bActiveDebug = CurrentConfig.bDrawSpawnDebug || ACDebugActor::IsSwordWaveDebugActive(AvatarActor);
	if (bActiveDebug && World)
	{
		const FQuat BoxQuat = SpawnRotation.Quaternion();
		DrawDebugBox(
			World,
			SpawnLocation,
			CurrentConfig.SpawnDebugBoxExtent,
			BoxQuat,
			CurrentConfig.SpawnDebugBoxColor,
			false,
			CurrentConfig.SpawnDebugDuration,
			0,
			2.0f
		);

		DrawDebugDirectionalArrow(
			World,
			SpawnLocation,
			SpawnLocation + SpawnRotation.Vector() * (CurrentConfig.SpawnDebugBoxExtent.X + 80.0f),
			15.0f,
			CurrentConfig.SpawnDebugBoxColor,
			false,
			CurrentConfig.SpawnDebugDuration,
			0,
			2.0f
		);
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = AvatarActor;
	SpawnParams.Instigator = Cast<APawn>(AvatarActor);
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ACSwrdWaveActor* SwordWave = World->SpawnActor<ACSwrdWaveActor>(
		CurrentConfig.SwordWaveClass,
		SpawnLocation,
		SpawnRotation,
		SpawnParams
	);

	if (SwordWave)
	{
		// 组装剑气伤害参数包
		FCDamageEffectParams WaveParams;
		WaveParams.SourceActor = AvatarActor;
		WaveParams.BaseDamage = (CurrentConfig.SwordWaveDamageOverride > 0.0f) ? CurrentConfig.SwordWaveDamageOverride : CurrentConfig.BaseDamage;
		WaveParams.ChargeMultiplier = 1.0f;
		WaveParams.PoiseDamage = CurrentConfig.PoiseDamage;
		WaveParams.HitStopDuration = CurrentConfig.HitStopDuration;
		WaveParams.HitReaction = CurrentConfig.HitReactionLevel;
		WaveParams.DamageEffectClass = DamageEffectClass;

		SwordWave->InitializeSwordWave(WaveParams);

		if (CurrentConfig.SwordWaveEnergyRestoreOverride > 0.0f)
		{
			SwordWave->SetEnergyRestoreAmount(CurrentConfig.SwordWaveEnergyRestoreOverride);
		}

		if (CurrentConfig.SwordWaveEnergyRestoreGEClass)
		{
			SwordWave->SetEnergyRestoreGEClass(CurrentConfig.SwordWaveEnergyRestoreGEClass);
		}

		// UE_LOG(LogTemp, Log, TEXT("[%s] SpawnSwordWave at Step %d (Class: %s, Damage: %.1f, EnergyRestore: %.1f)"),
			//*GetNameSafe(AvatarActor), CurrentExecutingIndex, *GetNameSafe(CurrentConfig.SwordWaveClass), WaveParams.BaseDamage, SwordWave->GetEnergyRestoreAmount());
	}
}
