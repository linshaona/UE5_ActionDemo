// make by linshao

#include "Components/CCombatComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/GameplayAbility.h"
#include "GameFramework/Character.h"
#include "Character/CBaseCharacter.h"
#include "Components/CCharacterMovementComponent.h"
#include "GameplayTags/Tags.h"
#include "Utils/CGameFunctionLibrary.h"
#include "AbilitySystem/Abilities/Player/CWaveAttack.h"
#include "Net/UnrealNetwork.h"

// Sets default values for this component's properties
UCCombatComponent::UCCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetIsReplicatedByDefault(true);
}

// Called when the game starts
void UCCombatComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UCCombatComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UCCombatComponent, CurAtkMode);
	DOREPLIFETIME(UCCombatComponent, WaveComboIndex);
}

UAbilitySystemComponent* UCCombatComponent::GetAbilitySystemComponent() const
{
	if (const IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(GetOwner()))
	{
		return ASI->GetAbilitySystemComponent();
	}
	return UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
}

void UCCombatComponent::TriggerSwitchModeCue(int32 Mode)
{
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		FGameplayCueParameters Params;
		Params.RawMagnitude = static_cast<float>(Mode);
		Params.Instigator = Cast<AActor>(GetOwner());
		Params.EffectCauser = Cast<AActor>(GetOwner());

		ASC->ExecuteGameplayCue(CTags::GameplayCue::Combat::SwitchMode, Params);
	}
}

void UCCombatComponent::InitAttackMode()
{
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		CurAtkMode = 0;
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
		{
			UCGameFunctionLibrary::SetAttackMode(ASC, CurAtkMode);
			TriggerSwitchModeCue(CurAtkMode);
		}
	}
}

void UCCombatComponent::SwitchAttackMode(int32 NewMode)
{
	if (CurAtkMode == NewMode)
	{
		return;
	}

	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		if (ASC->HasMatchingGameplayTag(CTags::Status::Dead))
		{
			return;
		}
	}

	if (GetOwner() && GetOwner()->HasAuthority())
	{
		const int32 OldMode = CurAtkMode;
		CurAtkMode = NewMode;
		UCGameFunctionLibrary::SetAttackMode(GetAbilitySystemComponent(), CurAtkMode);
		TriggerSwitchModeCue(CurAtkMode);
		OnAttackModeChanged.Broadcast(CurAtkMode, OldMode);
	}
	else
	{
		ServerSwitchAttackMode(NewMode);
	}
}

void UCCombatComponent::ServerSwitchAttackMode_Implementation(int32 NewMode)
{
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		if (ASC->HasMatchingGameplayTag(CTags::Status::Dead))
		{
			return;
		}
	}

	if (CurAtkMode != NewMode)
	{
		const int32 OldMode = CurAtkMode;
		CurAtkMode = NewMode;
		UCGameFunctionLibrary::SetAttackMode(GetAbilitySystemComponent(), CurAtkMode);
		TriggerSwitchModeCue(CurAtkMode);
		OnAttackModeChanged.Broadcast(CurAtkMode, OldMode);
	}
}

void UCCombatComponent::OnRep_CurAtkMode(int32 OldMode)
{
	// UE_LOG(LogTemp, Display, TEXT("[%s] Attack Mode Changed: %d -> %d"), *GetNameSafe(GetOwner()), OldMode, CurAtkMode);
	OnAttackModeChanged.Broadcast(CurAtkMode, OldMode);
}

void UCCombatComponent::OnRep_WaveComboIndex(int32 OldIndex)
{
	// UE_LOG(LogTemp, Verbose, TEXT("[%s] WaveComboIndex Replicated: %d -> %d"), *GetNameSafe(GetOwner()), OldIndex, WaveComboIndex);
}

void UCCombatComponent::AddAttackMode()
{
	if (ModeCnt <= 0) return;
	const int32 NewMode = (CurAtkMode + 1) % ModeCnt;

	SwitchAttackMode(NewMode);
}

void UCCombatComponent::SubAttackMode()
{
	if (ModeCnt <= 0) return;
	const int32 NewMode = (CurAtkMode - 1 + ModeCnt) % ModeCnt;
	SwitchAttackMode(NewMode);
}

void UCCombatComponent::NormalAttack()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!ASC)
	{
		// UE_LOG(LogTemp, Warning, TEXT("[%s] UCCombatComponent::NormalAttack: ASC is null!"), *GetNameSafe(GetOwner()));
		return;
	}

	// 1. 动态决议当前形态的攻击 Tag（下落/冲刺/地面普攻）
	FGameplayTag AtkTag = CTags::Input::NormalAttack;
	const ACharacter* OwnerChar = Cast<ACharacter>(GetOwner());
	const UCharacterMovementComponent* MovementComp = OwnerChar ? OwnerChar->GetCharacterMovement() : nullptr;
	const UCCharacterMovementComponent* MyMovementComp = Cast<UCCharacterMovementComponent>(MovementComp);

	if (MovementComp && MovementComp->IsFalling())
	{
		// 被外力击飞的滞空不可操作（主动跳跃才有空中攻击资格）：正规击飞另有 Knockdown 硬闸
		// 兜底，爆风击退（ApplyRadialKnockback）只位移+置位 Launched、不套技能锁，靠这里拦——
		// 否则被掀翻腾空中点攻击会打出下落攻击（2026-10-25 实测 bug）
		const ACBaseCharacter* BaseChar = Cast<ACBaseCharacter>(OwnerChar);
		if (BaseChar && BaseChar->IsBeingLaunched())
		{
			return;
		}
		AtkTag = CTags::Abilities::Player::AirAttack;
	}
	else if (MyMovementComp && MyMovementComp->IsSprinting())
	{
		AtkTag = CTags::Abilities::Player::RunAttack;
	}

	// 2. 如果当前处于 NormalAttack 的 ANS 预输入窗口中：只记录 Tag，等待 NotifyEnd 时触发下一段
	if (bCanPreInput)
	{
		SetPreInputTag(AtkTag);
		return;
	}

	// 3. 如果当前正在执行攻击 (拥有 Attacking / WaveAttacking / HeavyAttacking) 但尚未开启预输入窗口，缓存预输入而不是立即再次激活打断/覆盖
	const bool bIsAttacking = ASC->HasMatchingGameplayTag(CTags::Action::State::Attacking)
		|| ASC->HasMatchingGameplayTag(CTags::Action::State::WaveAttacking)
		|| ASC->HasMatchingGameplayTag(CTags::Action::State::HeavyAttacking);

	if (bIsAttacking)
	{
		SetPreInputTag(AtkTag);
		return;
	}

	// 4. 非攻击期（首段起手普攻）：直接请求激活 Ability
	FGameplayTagContainer AtkTags(AtkTag);
	ASC->TryActivateAbilitiesByTag(AtkTags);
}

void UCCombatComponent::HeavyAttack()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!ASC) return;
	FGameplayTagContainer AtkTags(CTags::Input::HeavyAttack);
	ASC->TryActivateAbilitiesByTag(AtkTags);
}

void UCCombatComponent::HeavyAttackEnd()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!ASC) return;
	FGameplayEventData Payload;
	Payload.Instigator = GetOwner();
	ASC->HandleGameplayEvent(CTags::Input::State::Complete, &Payload);

	if (GetOwner() && !GetOwner()->HasAuthority())
	{
		ServerHeavyAttackEnd();
	}
}

void UCCombatComponent::ServerHeavyAttackEnd_Implementation()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!ASC) return;
	FGameplayEventData Payload;
	Payload.Instigator = GetOwner();
	ASC->HandleGameplayEvent(CTags::Input::State::Complete, &Payload);
}

void UCCombatComponent::ServerWaveAttackComboInput_Implementation()
{
	// 与客户端本地的 TriggerWaveAttack(GA 激活中分支) 对称：把切段事件喂给服务器侧的
	// WaveAttack GA 实例（其 WaitComboEventTask 收到后 JumpToNextStep 同步跳段）
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		FGameplayEventData Payload;
		Payload.Instigator = GetOwner();
		Payload.EventTag = CTags::Input::WaveAttack;
		ASC->HandleGameplayEvent(CTags::Input::WaveAttack, &Payload);
	}
}

void UCCombatComponent::DoDodge()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!ASC)
	{
		// UE_LOG(LogTemp, Display, TEXT("[%s] UCCombatComponent::DoDodge: Fail to find ASC"), *GetNameSafe(GetOwner()));
		return;
	}

	// 取消窗口闸门：攻击进行中（普攻/重击/剑气连段）仅当攻击蒙太奇处于取消窗口
	//（UCancelWindow ANS 赋予的 Window.Cancel 标签）时，闪避才能取消当前攻击；
	// 窗口外的闪避输入直接忽略——不激活闪避、不消费预输入、不影响攻击状态
	const bool bIsAttacking = ASC->HasMatchingGameplayTag(CTags::Action::State::Attacking)
		|| ASC->HasMatchingGameplayTag(CTags::Action::State::WaveAttacking)
		|| ASC->HasMatchingGameplayTag(CTags::Action::State::HeavyAttacking);
	if (bIsAttacking && !ASC->HasMatchingGameplayTag(CTags::Window::Cancel))
	{
		UE_LOG(LogTemp, Verbose, TEXT("[%s] DoDodge ignored: attacking & outside cancel window"), *GetNameSafe(GetOwner()));
		return;
	}

	// 闪避时清空预输入，避免闪避后继续触发之前的攻击预输入
	ClearPreInput();
	bHasBufferedWaveAttack = false;
	bInWaveComboWindow = false;

	FGameplayTagContainer DodgeTags(CTags::Input::Dodge);
	ASC->TryActivateAbilitiesByTag(DodgeTags);
}

bool UCCombatComponent::TryMoveCancelAttack()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!ASC)
	{
		return false;
	}

	// 泛化后的移动取消闸门：只要求"移动取消窗口开着"（UCMoveCancelWindow ANS 赋予的
	// Window.MoveCancel 标签，与闪避取消的 Window.Cancel 为兄弟标签互不通用）。
	// 取消对象不再硬编码攻击三件套——由 GetAnimatingAbility 反查"当前蒙太奇的驱动 GA"：
	// 窗口摆在哪个 GA 的蒙太奇上，哪个 GA 的后摇就可被移动取消（攻击、技能、道具、
	// 任何 AbilityTask_PlayMontageAndWait 驱动的 GA 皆可），无需每类 GA 改一次组件。
	// 无驱动 GA（纯演出蒙太奇，如击飞/起身）时窗口对移动无意义，直接不取消。
	if (!ASC->HasMatchingGameplayTag(CTags::Window::MoveCancel))
	{
		return false;
	}

	UGameplayAbility* AnimatingAbility = ASC->GetAnimatingAbility();
	if (!AnimatingAbility)
	{
		return false;
	}

	// 与闪避取消对齐：取消时清空预输入与连段缓存，避免取消后残留旧输入接出旧招
	ClearPreInput();
	bHasBufferedWaveAttack = false;
	bInWaveComboWindow = false;

	// 精确取消当前驱动蒙太奇的 GA：其 PlayMontageAndWait (bStopWhenAbilityEnds) 随 EndAbility
	// 自动停止蒙太奇并走 OnCancelled 路径，后摇即刻结束、恢复自由移动
	AnimatingAbility->K2_CancelAbility();

	return true;
}

void UCCombatComponent::OnWaveAttackInput()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!ASC)
	{
		// UE_LOG(LogTemp, Warning, TEXT("[%s] UCCombatComponent::OnWaveAttackInput: ASC is null!"), *GetNameSafe(GetOwner()));
		return;
	}

	// 1. 如果当前正处于连段窗口中，立即直接触发下一段攻击
	if (bInWaveComboWindow)
	{
		UE_LOG(LogTemp, Warning, TEXT("[%s] OnWaveAttackInput: PATH 1 - InWindow=true, triggering immediately"), *GetNameSafe(GetOwner()));
		bHasBufferedWaveAttack = false;
		TriggerWaveAttack();
		return;
	}

	// 2. 如果当前正在执行攻击 (拥有 Attacking 或 WaveAttacking 状态 Tag)，且尚未开启窗口：记录预输入
	const bool bHasAttacking = ASC->HasMatchingGameplayTag(CTags::Action::State::Attacking);
	const bool bHasWaveAttacking = ASC->HasMatchingGameplayTag(CTags::Action::State::WaveAttacking);
	const bool bIsAttacking = bHasAttacking || bHasWaveAttacking;

	if (bIsAttacking)
	{
		UE_LOG(LogTemp, Warning, TEXT("[%s] OnWaveAttackInput: PATH 2 - Buffering (Attacking=%d, WaveAttacking=%d, InWindow=%d)"), *GetNameSafe(GetOwner()), bHasAttacking, bHasWaveAttacking, bInWaveComboWindow);
		bHasBufferedWaveAttack = true;
		return;
	}

	// 3. 非攻击期（例如自由移动、翻滚结束、或连段保留期）：直接触发攻击
	UE_LOG(LogTemp, Warning, TEXT("[%s] OnWaveAttackInput: PATH 3 - Not attacking, direct trigger (Attacking=%d, WaveAttacking=%d, InWindow=%d)"), *GetNameSafe(GetOwner()), bHasAttacking, bHasWaveAttacking, bInWaveComboWindow);
	TriggerWaveAttack();
}

void UCCombatComponent::WaveAttack()
{
	OnWaveAttackInput();
}

void UCCombatComponent::TriggerWaveAttack()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!ASC) return;

	// 触发新一段攻击时，清理连段保留倒计时，避免攻击中途重置 ComboIndex
	ClearWaveComboKeepTimer();

	// 清理预输入标志
	bHasBufferedWaveAttack = false;

	// 关键：如果 WaveAttack GA 已经处于激活状态（正在播放某段攻击），向其发送 GameplayEvent 触发原 GA 内的 Section 跳转！
	if (ASC->HasMatchingGameplayTag(CTags::Action::State::WaveAttacking))
	{
		UE_LOG(LogTemp, Warning, TEXT("[%s] TriggerWaveAttack: GA active, sending HandleGameplayEvent (InWindow=%d, ComboIdx=%d)"), *GetNameSafe(GetOwner()), bInWaveComboWindow, WaveComboIndex);
		FGameplayEventData Payload;
		Payload.Instigator = GetOwner();
		Payload.EventTag = CTags::Input::WaveAttack;
		ASC->HandleGameplayEvent(CTags::Input::WaveAttack, &Payload);
		return;
	}

	// 否则，说明 GA 当前未运行（首段攻击 / 翻滚后接招 / 动画播完后在1.5s内接招），通过 Tag 激活 GA
	UE_LOG(LogTemp, Warning, TEXT("[%s] TriggerWaveAttack: GA not active, TryActivateAbilitiesByTag (InWindow=%d, ComboIdx=%d)"), *GetNameSafe(GetOwner()), bInWaveComboWindow, WaveComboIndex);
	FGameplayTagContainer TagContainer;
	TagContainer.AddTag(CTags::Input::WaveAttack);
	ASC->TryActivateAbilitiesByTag(TagContainer);
}

void UCCombatComponent::AdvanceWaveComboIndex()
{
	if (MaxWaveComboSteps <= 0) return;
	WaveComboIndex = (WaveComboIndex + 1) % MaxWaveComboSteps;
	OnWaveComboIndexChanged.Broadcast(WaveComboIndex);
}

void UCCombatComponent::ResetWaveCombo()
{
	ClearWaveComboKeepTimer();
	const int32 OldIndex = WaveComboIndex;
	WaveComboIndex = 0;
	bInWaveComboWindow = false;
	bHasBufferedWaveAttack = false;

	if (OldIndex != 0)
	{
		OnWaveComboIndexChanged.Broadcast(0);
	}
}

void UCCombatComponent::StartWaveComboKeepTimer()
{
	ClearWaveComboKeepTimer();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			WaveComboTimerHandle,
			this,
			&UCCombatComponent::OnWaveComboKeepExpired,
			WaveComboKeepTime,
			false
		);
	}
}

void UCCombatComponent::OnWaveComboKeepExpired()
{
	// 连段保留窗口到期未续招 → 连段链终结：让 WaveAttack GA 按最后执行的段施加中断冷却，再归零连段索引
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		// 不能用 FindAbilitySpecFromClass(UCWaveAttack::StaticClass())：它是精确类匹配，
		// 实际授予的是蓝图子类（GA_WaveAttack_C）时永远查不到 → 这里用 IsA 遍历匹配
		for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
		{
			if (Spec.Ability && Spec.Ability->IsA(UCWaveAttack::StaticClass()))
			{
				if (UCWaveAttack* WaveAbility = Cast<UCWaveAttack>(Spec.GetPrimaryInstance()))
				{
					WaveAbility->ApplyWindowExpiredCooldown();
				}
				break;
			}
		}
	}

	ResetWaveCombo();
}

void UCCombatComponent::ClearWaveComboKeepTimer()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WaveComboTimerHandle);
	}
}

void UCCombatComponent::OnWaveComboWindowBegin()
{
	UE_LOG(LogTemp, Warning, TEXT("[%s] OnWaveComboWindowBegin: InWindow %d->true, Buffered=%d, ComboIdx=%d"), *GetNameSafe(GetOwner()), bInWaveComboWindow, bHasBufferedWaveAttack, WaveComboIndex);
	bInWaveComboWindow = true;
	OnWaveComboWindowChanged.Broadcast(true);
}

void UCCombatComponent::OnWaveComboWindowEnd(bool bConsumeBufferedInput)
{
	UE_LOG(LogTemp, Warning, TEXT("[%s] OnWaveComboWindowEnd: InWindow %d->false, Buffered=%d, ComboIdx=%d, Consume=%d"),
		*GetNameSafe(GetOwner()), bInWaveComboWindow, bHasBufferedWaveAttack, WaveComboIndex, bConsumeBufferedInput);

	// 若有关闭瞬间的预输入：趁窗口仍开启先触发切段（JumpToNextStep 的防跳招防线要求 IsInWaveComboWindow），
	// 再关窗口；若先关窗再触发，这次输入会被防线静默拦截，造成丢输入
	if (bConsumeBufferedInput && bInWaveComboWindow && bHasBufferedWaveAttack)
	{
		UE_LOG(LogTemp, Warning, TEXT("[%s] OnWaveComboWindowEnd: Consuming buffered input, calling TriggerWaveAttack"), *GetNameSafe(GetOwner()));
		bHasBufferedWaveAttack = false;
		TriggerWaveAttack();

		// 上面的切段链路（JumpToNextStep 内部）会回调本函数关窗，已关则无需重复收尾
		if (!bInWaveComboWindow)
		{
			return;
		}
	}

	bInWaveComboWindow = false;
	OnWaveComboWindowChanged.Broadcast(false);
}

bool UCCombatComponent::GetWaveComboKeepRemainingTime(float& OutTimeRemaining, float& OutTotalDuration) const
{
	OutTimeRemaining = 0.0f;
	OutTotalDuration = WaveComboKeepTime;

	if (UWorld* World = GetWorld())
	{
		if (World->GetTimerManager().IsTimerActive(WaveComboTimerHandle))
		{
			OutTimeRemaining = World->GetTimerManager().GetTimerRemaining(WaveComboTimerHandle);
			return true;
		}
	}
	return false;
}


void UCCombatComponent::ClearPreInput()
{
	bCanPreInput = false;
	PreInputTag = FGameplayTag::EmptyTag;
}

bool UCCombatComponent::TryConsumePreInput()
{
	if (!PreInputTag.IsValid())
	{
		return false;
	}

	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!ASC)
	{
		ClearPreInput();
		return false;
	}

	const FGameplayTag TagToTrigger = PreInputTag;
	ClearPreInput();

	FGameplayEventData Payload;
	Payload.Instigator = GetOwner();
	ASC->HandleGameplayEvent(TagToTrigger, &Payload);

	return true;
}

void UCCombatComponent::InvalidateWeaponCache()
{
	CachedWeaponActor.Reset();
	CachedWeaponSocketComponent.Reset();
	CachedAttachedActors.Reset();
}

const TArray<TWeakObjectPtr<AActor>>& UCCombatComponent::GetOrCacheAttachedActors()
{
	if (CachedAttachedActors.Num() > 0)
	{
		bool bAllValid = true;
		for (const TWeakObjectPtr<AActor>& ActorPtr : CachedAttachedActors)
		{
			if (!ActorPtr.IsValid())
			{
				bAllValid = false;
				break;
			}
		}
		if (bAllValid)
		{
			return CachedAttachedActors;
		}
	}

	CachedAttachedActors.Reset();
	if (AActor* OwnerActor = GetOwner())
	{
		TArray<AActor*> Attached;
		OwnerActor->GetAttachedActors(Attached);
		CachedAttachedActors.Reserve(Attached.Num());
		for (AActor* Actor : Attached)
		{
			if (Actor) CachedAttachedActors.Add(Actor);
		}
	}
	return CachedAttachedActors;
}

USceneComponent* UCCombatComponent::ResolveAndCacheWeaponSocketComponent(TSubclassOf<AActor> WeaponClass, FName SocketStart, FName SocketEnd)
{
	if (CachedWeaponSocketComponent.IsValid() && CachedWeaponActor.IsValid())
	{
		if (!WeaponClass || CachedWeaponActor->IsA(WeaponClass))
		{
			USceneComponent* Comp = CachedWeaponSocketComponent.Get();
			if (Comp && Comp->DoesSocketExist(SocketStart) && Comp->DoesSocketExist(SocketEnd))
			{
				return Comp;
			}
		}
	}

	GetOrCacheAttachedActors();

	for (const TWeakObjectPtr<AActor>& ActorPtr : CachedAttachedActors)
	{
		AActor* AttachedActor = ActorPtr.Get();
		if (AttachedActor && (!WeaponClass || AttachedActor->IsA(WeaponClass)))
		{
			if (USceneComponent* Root = AttachedActor->GetRootComponent())
			{
				if (Root->DoesSocketExist(SocketStart) && Root->DoesSocketExist(SocketEnd))
				{
					CachedWeaponActor = AttachedActor;
					CachedWeaponSocketComponent = Root;
					return Root;
				}
			}

			TInlineComponentArray<USceneComponent*, 8> ChildComponents;
			AttachedActor->GetComponents(ChildComponents);
			for (USceneComponent* Comp : ChildComponents)
			{
				if (Comp && Comp->DoesSocketExist(SocketStart) && Comp->DoesSocketExist(SocketEnd))
				{
					CachedWeaponActor = AttachedActor;
					CachedWeaponSocketComponent = Comp;
					return Comp;
				}
			}
		}
	}

	return nullptr;
}

