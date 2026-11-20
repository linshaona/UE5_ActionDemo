// Fill out your copyright notice in the Description page of Project Settings.

#include "Character/CPlayerCharacter.h"

#include "Character/CBossEnemy.h"
#include "EnhancedInputComponent.h"
#include "AbilitySystem/CPlayerAttributeSet.h"
#include "GameplayTags/Tags.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/CLockedTargetComponent.h"
#include "Components/CCombatComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimInstance.h"
#include "Components/CMotionWarpingComponent.h"
#include "Settings/CGameUserSettings.h"
#include "Player/CPlayerState.h"
#include "Games/CGameMode.h"
#include "AbilitySystemComponent.h"
#include "GameplayTags/Tags.h"
#include "Utils/CGameFunctionLibrary.h"
#include "Net/UnrealNetwork.h"
#include "UI/CPlayerWidget.h"
#include "UI/CPlayerNameplateWidget.h"
#include "Components/WidgetComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Interfaces/CLockOnTargetInterface.h"
#include "Blueprint/UserWidget.h"
#include "Perception/AIPerceptionSystem.h"
#include "Perception/AISense_Sight.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Sound/SoundBase.h"

// Sets default values
ACPlayerCharacter::ACPlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UCCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	MyMovementComponent = Cast<UCCharacterMovementComponent>(GetCharacterMovement());

	// 击飞表现路由：玩家类型用 Player cue（每角色类型一张 cue 资产）
	KnockupCueTag = CTags::GameplayCue::Combat::KnockupPlayer;

	// 受击表现路由：玩家类型用 Player cue（玩家资产含滞空受击表现）
	HitReactCueTag = CTags::GameplayCue::Combat::HitReactPlayer;

	// 破韧倒地表路由：玩家类型用 Player cue（每角色类型一张 cue 资产）
	KnockdownCueTag = CTags::GameplayCue::Combat::KnockdownPlayer;

	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);

	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	//component init
	LockedComp = CreateDefaultSubobject<UCLockedTargetComponent>(TEXT("LockedComp"));
	MotionWarpingComp = CreateDefaultSubobject<UCMotionWarpingComponent>(TEXT("MotionWarpingComp"));
	CombatComp = CreateDefaultSubobject<UCCombatComponent>(TEXT("CombatComp"));

	// 头顶名牌（仅 coop 对局显示远程队友名字，显隐由 UCPlayerNameplateWidget 本地判定；
	// bOwnerNoSee 使自己看不到自己的名牌；WidgetClass 在 BP_PlayerCharacter 中配置）
	NameplateWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("NameplateWidget"));
	NameplateWidget->SetupAttachment(GetCapsuleComponent());
	NameplateWidget->SetRelativeLocation(FVector(0.0f, 0.0f, 120.0f));
	NameplateWidget->SetWidgetSpace(EWidgetSpace::Screen);
	NameplateWidget->SetDrawSize(FVector2D(160.0f, 30.0f));
	NameplateWidget->bOwnerNoSee = true;

	// 药瓶组件（喝药蒙太奇期间由 UCShowPotionNotifyState 显隐；挂 hand_l 的 hand_l_Drink
	// socket——socket 由编辑器侧建好调姿，未加时先钉在网格体原点不碍事）
	PotionMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PotionMeshComponent"));
	PotionMeshComponent->SetupAttachment(GetMesh(), TEXT("hand_l_Drink"));
	PotionMeshComponent->SetHiddenInGame(true);
	PotionMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 10.0f;

	bReplicates = true;
}

UAttributeSet* ACPlayerCharacter::GetAttributeSet() const
{
	ACPlayerState* CPlayerState = Cast<ACPlayerState>(GetPlayerState());
	if (!IsValid(CPlayerState)) return nullptr;

	return CPlayerState->GetAttributeSet();
}

UAbilitySystemComponent* ACPlayerCharacter::GetAbilitySystemComponent() const
{
	ACPlayerState* CPlayerState = Cast<ACPlayerState>(GetPlayerState());
	if (!IsValid(CPlayerState)) return nullptr;

	return CPlayerState->GetAbilitySystemComponent();
}

void ACPlayerCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	// UE_LOG(LogTemp,Display,TEXT("PossessedBy %s"),*GetName());
	if (!IsValid(GetAbilitySystemComponent())|| !HasAuthority()) return;

	GetAbilitySystemComponent()->InitAbilityActorInfo(GetPlayerState(),this);
	OnASCInitialized.Broadcast(GetAbilitySystemComponent(),GetAttributeSet());
	GiveStartupAbilities();
	InitializeAttributes();

	// 监听生命值变化以维护存活标记
	BindHealthChangeListener();

	// 赋予并应用持续的体力自动恢复 GE (GE_StaminaRegen)
	if (GE_StaminaRegen)
	{
		FGameplayEffectContextHandle ContextHandle = GetAbilitySystemComponent()->MakeEffectContext();
		ContextHandle.AddSourceObject(this);
		FGameplayEffectSpecHandle SpecHandle = GetAbilitySystemComponent()->MakeOutgoingSpec(GE_StaminaRegen, 1.0f, ContextHandle);
		if (SpecHandle.IsValid())
		{
			GetAbilitySystemComponent()->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
		}
	}

	if (CombatComp)
	{
		CombatComp->InitAttackMode();
	}

	UCPlayerAttributeSet* CAttributeSet = Cast<UCPlayerAttributeSet>(GetAttributeSet());
	if (!IsValid(CAttributeSet)) return;
}

void ACPlayerCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ThisClass, CurrentBottleMesh);
	DOREPLIFETIME(ThisClass, CurrentBottleTransform);
	DOREPLIFETIME(ThisClass, bDrinkingPotion);
}

void ACPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopHeavyChargeLoopFXLocal();

	Super::EndPlay(EndPlayReason);

	// 联机重生会创建新 pawn：移除旧 HUD 防止叠层（新 pawn 的 BeginPlay 会重新创建并绑定）
	if (IsValid(PlayerWidget))
	{
		PlayerWidget->RemoveFromParent();
	}
	PlayerWidget = nullptr;

	// 锁定标记显示在目标身上且仅本地可见，角色销毁/重生时兜底隐藏
	if (IsValid(LockedComp) && IsValid(LockedComp->GetCurLockedTarget()))
	{
		if (ICLockOnTargetInterface* LockTarget = Cast<ICLockOnTargetInterface>(LockedComp->GetCurLockedTarget()))
		{
			LockTarget->SetLockOnWidgetVisible(false);
		}
	}
}

void ACPlayerCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	// 名牌宿主推送兜底：客户端 PlayerState 复制晚于 BeginPlay 时补推（幂等）
	PushNameplateInit();

	if (!IsValid(GetAbilitySystemComponent())) return;

	GetAbilitySystemComponent()->InitAbilityActorInfo(GetPlayerState(),this);
	OnASCInitialized.Broadcast(GetAbilitySystemComponent(),GetAttributeSet());

	UCPlayerAttributeSet* CAttributeSet = Cast<UCPlayerAttributeSet>(GetAttributeSet());
	if (!IsValid(CAttributeSet)) return;
}

// Called when the game starts or when spawned
void ACPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	// 注册自身为 AI 视觉感知的刺激源，使敌人 AI Perception 能够正常检测到玩家
	UAIPerceptionSystem::RegisterPerceptionStimuliSource(this, UAISense_Sight::StaticClass(), this);

	// 记录蓝图配置的弹簧臂基础臂长与机位偏移（需早于 HandleLockedTargetChanged 初始回调，供完美闪避与 Boss 锁定构图共用）
	if (CameraBoom)
	{
		CameraBaseArmLength = CameraBoom->TargetArmLength;
		CameraZoomTargetLength = CameraBaseArmLength;
		CameraBaseSocketOffset = CameraBoom->SocketOffset;
		CameraTargetSocketOffset = CameraBaseSocketOffset;
	}

	if (LockedComp)
	{
		LockedComp->OnLockStateChanged.AddDynamic(this, &ACPlayerCharacter::SetLockedMovement);

		// 锁定标记只在本地控制端显示
		if (IsLocallyControlled())
		{
			LockedComp->OnLockedTargetChanged.AddDynamic(this, &ACPlayerCharacter::HandleLockedTargetChanged);

			// 处理绑定前已经处于锁定状态的情况
			if (LockedComp->GetCurLockedTarget())
			{
				HandleLockedTargetChanged(LockedComp->GetCurLockedTarget(), nullptr);
			}
		}
	}

	if (IsLocallyControlled())
	{
		OnASCInitialized.AddDynamic(this, &ACPlayerCharacter::HandleASCInitialized);

		// 如果 ASC 已经初始化完成（例如在 Standalone/ListenServer 上 PossessedBy 先于 BeginPlay 执行），直接初始化 UI
		if (GetAbilitySystemComponent() && GetAttributeSet())
		{
			HandleASCInitialized(GetAbilitySystemComponent(), GetAttributeSet());
		}
	}

	// 头顶名牌：UMG 无 WidgetComponent→Owner 反查 API，由宿主主动推送初始化
	//（客户端 PlayerState 晚到时由 OnRep_PlayerState 再推一次）
	PushNameplateInit();

	// 重生广播：死亡 UI 借此隐藏（初次进局的广播无害，界面本来就不在死亡态）
	OnPlayerRespawned.Broadcast();
}

void ACPlayerCharacter::PushNameplateInit()
{
	if (NameplateWidget)
	{
		if (UCPlayerNameplateWidget* Nameplate = Cast<UCPlayerNameplateWidget>(NameplateWidget->GetWidget()))
		{
			Nameplate->InitFromPlayer(this);
		}
	}
}

void ACPlayerCharacter::HandleASCInitialized(UAbilitySystemComponent* ASC, UAttributeSet* AS)
{
	if (!IsLocallyControlled()) return;

	if (!PlayerWidget && PlayerWidgetClass)
	{
		APlayerController* PC = Cast<APlayerController>(GetController());
		if (PC)
		{
			PlayerWidget = CreateWidget<UCPlayerWidget>(PC, PlayerWidgetClass);
			if (PlayerWidget)
			{
				PlayerWidget->AddToViewport();
			}
		}
	}

	if (PlayerWidget)
	{
		PlayerWidget->InitializePlayerWidget(ASC, this);
	}
}

void ACPlayerCharacter::HandleLockedTargetChanged(AActor* NewTarget, AActor* OldTarget)
{
	if (!IsLocallyControlled()) return;

	// 锁定标记挂在目标身上、各客户端本地显隐：只有锁定者自己能看到
	// 敌人死亡/超范围/被遮挡的自动解锁广播 nullptr，会顺带隐藏旧目标的标记
	if (ICLockOnTargetInterface* OldLockTarget = Cast<ICLockOnTargetInterface>(OldTarget))
	{
		OldLockTarget->SetLockOnWidgetVisible(false);
	}
	if (ICLockOnTargetInterface* NewLockTarget = Cast<ICLockOnTargetInterface>(NewTarget))
	{
		NewLockTarget->SetLockOnWidgetVisible(true);
	}

	RefreshBossLockOnCameraFraming(NewTarget);
}

float ACPlayerCharacter::GetRestingCameraArmLength() const
{
	return bLockedOnBoss ? (CameraBaseArmLength + BossLockOnExtraArmLength) : CameraBaseArmLength;
}

void ACPlayerCharacter::RefreshBossLockOnCameraFraming(AActor* LockedTarget)
{
	bLockedOnBoss = Cast<ACBossEnemy>(LockedTarget) != nullptr;
	CameraTargetSocketOffset = bLockedOnBoss
		? (CameraBaseSocketOffset + FVector(0.0f, 0.0f, BossLockOnSocketZOffset))
		: CameraBaseSocketOffset;

	// 完美闪避拉近定时器仍在期间保留拉近臂长，结束回调会再按最新的 bLockedOnBoss 回弹
	if (!GetWorldTimerManager().IsTimerActive(PerfectDodgeZoomTimerHandle))
	{
		CameraZoomTargetLength = GetRestingCameraArmLength();
	}
}

void ACPlayerCharacter::PlayPerfectDodgeCameraZoom()
{
	// 相机属于本地视角，联机时其它端不响应（Cue 会在各端执行）
	if (!IsLocallyControlled() || !CameraBoom) return;

	// 与全局时停共用游戏时间：慢动作期间保持拉近，时停结束时自然开始回弹
	CameraZoomTargetLength = PerfectDodgeZoomArmLength;
	GetWorldTimerManager().SetTimer(
		PerfectDodgeZoomTimerHandle,
		this, &ACPlayerCharacter::EndPerfectDodgeCameraZoom,
		PerfectDodgeZoomHoldTime, false);
}

void ACPlayerCharacter::EndPerfectDodgeCameraZoom()
{
	// 回弹目标恢复为当前常驻臂长（锁定 Boss 时回 Boss 构图臂长，否则回基础臂长），由 Tick 插值平滑拉回
	CameraZoomTargetLength = GetRestingCameraArmLength();
}

void ACPlayerCharacter::OnDied()
{
	Super::OnDied();

	// 服务端清除复制状态，拥有者在收到死亡状态时立刻结束本地镜头追踪。
	if ((HasAuthority() || IsLocallyControlled()) && LockedComp && LockedComp->GetLocked())
	{
		LockedComp->HandleLocked(false);
	}

	// 死亡 UI 倒计时取值由 GameMode 策略决定（single=复活倒计时；联机对局=0，死亡结算由对局接管）——角色只广播不持策略
	if (IsLocallyControlled())
	{
		float RespawnCountdown = 0.0f;
		if (ACGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ACGameMode>() : nullptr)
		{
			RespawnCountdown = GM->GetRespawnCountdown(Cast<APlayerController>(GetController()));
		}
		OnPlayerDied.Broadcast(RespawnCountdown);
	}
}

void ACPlayerCharacter::PresentRevive()
{
	// 复活表现（各端本地，复活 GameplayCue 的执行体）：退出布娃娃 + 起身蒙太奇。
	// 幂等：OnRep_Alive 兜底、cue 与服务器路径可能先后触发，重复调用无害
	RecoverFromRagdoll();
	if (GetupMontage)
	{
		PlayAnimMontage(GetupMontage);
	}
}

void ACPlayerCharacter::RespawnAtTransform(const FTransform& SpawnTransform)
{
	if (!HasAuthority()) return;

	// 复活原语（全模式唯一复活路径）第一步：清死亡状态（Dead 标签跨 pawn 存活需显式移除）。
	// 血量和药瓶库存由下一步重施的初始化 GE 恢复。
	if (ACPlayerState* CPS = Cast<ACPlayerState>(GetPlayerState()))
	{
		CPS->ResetForRespawn();
	}

	// 属性重置必须经 GameplayEffect：GE 修改的属性才复制到各端；
	// 直接 SetNumericAttributeBase 只改服务端本地——客户端的血量/存活状态永远收不到复活信息
	//（InitializeAttributesEffect 在 BP_PlayerCharacter 类默认值中配置为 GE_InitAttribute）
	ApplyInitializeAttributesEffect();

	// 传送到复活点（死亡时胶囊无碰撞，传送不会被阻挡）
	TeleportTo(SpawnTransform.GetLocation(), SpawnTransform.Rotator(), false, true);
	// UE_LOG(LogTemp, Display, TEXT("[REV-DBG][Server] %s TeleportTo=%d target=%s now=%s"),
	// 	*GetNameSafe(this), bTeleported ? 1 : 0,
	// 	*SpawnTransform.GetLocation().ToString(), *GetActorLocation().ToString());

	// 复活表现经 GameplayCue 分发：ExecuteGameplayCue 在服务器本地执行并复制到所有客户端，
	// 各端各自退出布娃娃 + 播起身蒙太奇。此前只在服务器 PlayAnimMontage，客户端收到的
	// 蒙太奇复制与本地布娃娃恢复（OnRep_Alive）互相踩——客户端永远看不到起身动画
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		FGameplayCueParameters CueParams;
		CueParams.Location = SpawnTransform.GetLocation();
		ASC->ExecuteGameplayCue(CTags::GameplayCue::Combat::Revive, CueParams);
	}

	// 复活广播：死亡 UI 借此隐藏（本地广播；客户端侧隐藏由标签清除 + OnRep_Alive 驱动）
	OnPlayerRespawned.Broadcast();

	// 复活后状态快照（B1/B2 验证）：位置、碰撞、移动模式
	// UE_LOG(LogTemp, Display, TEXT("[REV-DBG][Server] revived snapshot %s: pos=%s capsule=%s movemode=%d"),
	// 	*GetNameSafe(this),
	// 	*GetActorLocation().ToString(),
	// 	*GetCapsuleComponent()->GetCollisionProfileName().ToString(),
	// 	static_cast<int32>(GetCharacterMovement()->MovementMode));
}

// Called every frame
void ACPlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 同步冲刺状态供动画蓝图快速读取
	if (MyMovementComponent)
	{
		bIsSprinting = MyMovementComponent->IsSprinting();
	}

	// 完美闪避镜头拉近/回弹 & Boss 锁定镜头构图：弹簧臂长与机位偏移平滑插值
	if (CameraBoom)
	{
		if (!FMath::IsNearlyEqual(CameraBoom->TargetArmLength, CameraZoomTargetLength, 0.5f))
		{
			CameraBoom->TargetArmLength = FMath::FInterpTo(
				CameraBoom->TargetArmLength, CameraZoomTargetLength, DeltaTime, CameraZoomInterpSpeed);
		}
		if (!CameraBoom->SocketOffset.Equals(CameraTargetSocketOffset, 0.5f))
		{
			CameraBoom->SocketOffset = FMath::VInterpTo(
				CameraBoom->SocketOffset, CameraTargetSocketOffset, DeltaTime, BossLockOnCameraInterpSpeed);
		}
	}

	// 检测运动 -> 静止的瞬间（仅在锁定状态下检测并触发延迟转身对齐目标）
	const float Speed2D = GetVelocity().Size2D();
	const bool bIsCurrentlyMoving = bHasMoveInput || (Speed2D > 10.0f);

	if (bWasMoving && !bIsCurrentlyMoving && GetIsLocked() && IsLocallyControlled())
	{
		ScheduleTurnInPlace(TurnInPlaceDelay);
	}
	bWasMoving = bIsCurrentlyMoving;

	// 处理原地转向（蒙太奇转身或小角度平滑过渡）的旋转插值
	if (bIsTurningInPlace)
	{
		UpdateTurnInPlace(DeltaTime);
	}
}

// Called to bind functionality to input
void ACPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ThisClass::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ThisClass::Move);
	EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Completed, this, &ThisClass::MoveEnd); // for gamepad
	EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &ThisClass::LookMouse);

	// Looking
	EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ThisClass::LookGamepad);

		// Dodge & Sprint （keyboard）
		EnhancedInputComponent->BindAction(DodgeOrSprintAction, ETriggerEvent::Started, this, &ThisClass::DashKeyPressed);
		EnhancedInputComponent->BindAction(DodgeOrSprintAction, ETriggerEvent::Completed, this, &ThisClass::DashKeyReleased);

		// Lock
		EnhancedInputComponent->BindAction(LockAction, ETriggerEvent::Started, this, &ThisClass::Locked);
		// 切换目标：手柄摇杆逐帧直切（IMC 自带死区）；鼠标路径走累积防抖（Mouse2D 裸增量阈值过滤）
		EnhancedInputComponent->BindAction(SwitchTargetAction, ETriggerEvent::Triggered, this, &ThisClass::SwitchTarget);
		if (SwitchTargetMouseAction)
		{
			EnhancedInputComponent->BindAction(SwitchTargetMouseAction, ETriggerEvent::Triggered, this, &ThisClass::SwitchTargetMouse);
		}

		// Ability Inputs
		EnhancedInputComponent->BindAction(NormalAttackAction, ETriggerEvent::Started, this, &ThisClass::NormalAttack);

		if (WaveAttackAction)
		{
			EnhancedInputComponent->BindAction(WaveAttackAction, ETriggerEvent::Started, this, &ThisClass::WaveAttack);
		}

		// 喝药输入（IA 资产在 BP_PlayerCharacter 中赋值）
		if (DrinkHpPotionAction)
		{
			EnhancedInputComponent->BindAction(DrinkHpPotionAction, ETriggerEvent::Started, this, &ThisClass::DoDrinkHpPotion);
		}
		if (DrinkManaPotionAction)
		{
			EnhancedInputComponent->BindAction(DrinkManaPotionAction, ETriggerEvent::Started, this, &ThisClass::DoDrinkManaPotion);
		}

		// 行走模式切换（IA 资产在 BP_PlayerCharacter 中赋值）
		if (WalkAction)
		{
			EnhancedInputComponent->BindAction(WalkAction, ETriggerEvent::Started, this, &ThisClass::ToggleWalkMode);
		}

		// Switch mode
		EnhancedInputComponent->BindAction(AddAttackModeAction, ETriggerEvent::Started, this, &ThisClass::AddAttackMode);
		EnhancedInputComponent->BindAction(SubAttackModeAction, ETriggerEvent::Started, this, &ThisClass::SubAttackMode);

		EnhancedInputComponent->BindAction(HeavyAttackAction, ETriggerEvent::Started, this, &ThisClass::HeavyAttack);
		EnhancedInputComponent->BindAction(HeavyAttackAction, ETriggerEvent::Completed, this, &ThisClass::HeavyAttackEnd);
	}
	else
	{
		// UE_LOG(LogTemp, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system."), *GetNameSafe(this));
	}
}

UMotionWarpingComponent* ACPlayerCharacter::GetMotionWarpingComponent() const
{
	return MotionWarpingComp;
}

void ACPlayerCharacter::Move(const FInputActionValue& Value)
{
	// 死亡后仅保留视角：不消费移动输入（位移由 MOVE_None 锁死，这里避免残留冲刺/转身状态）
	if (!GetAlive())
	{
		MovementVector = FVector2D::ZeroVector;
		bHasMoveInput = false;
		return;
	}

	MovementVector = Value.Get<FVector2D>();
	bHasMoveInput = !MovementVector.IsNearlyZero();

	// 移动取消：移动取消窗口 (UCMoveCancelWindow ANS 赋予的 Window.MoveCancel) 内输入移动，
	// 取消当前攻击后摇并清空预输入缓存，随后正常执行下方移动逻辑
	if (bHasMoveInput && CombatComp)
	{
		CombatComp->TryMoveCancelAttack();
	}

	// 如果玩家已经按住超过冲刺判定时间，再从静止恢复移动时，把冲刺状态接回来
	if (bHasMoveInput
		&& bSprintPressed
		&& bSprintHoldQualified
		&& MyMovementComponent
		&& !MyMovementComponent->IsSprinting())
	{
		DoSprintStart();
	}

	// 玩家输入移动时立即取消等待的转身，并打断正在播放的原地转向蒙太奇
	if (bHasMoveInput)
	{
		CancelTurnInPlaceTimer();

		if (bIsTurningInPlace)
		{
			StopTurnInPlace(0.15f);
		}
	}

	MovementVector = MovementVector.GetClampedToMaxSize(1.0f);

	DoMove(MovementVector.X, MovementVector.Y);
}

void ACPlayerCharacter::MoveEnd()
{
	bHasMoveInput = false;

	if (MyMovementComponent && MyMovementComponent->IsSprinting())
	{
		DoSprintEnd();
	}
}

void ACPlayerCharacter::LookMouse(const FInputActionValue& Value)
{
	const FVector2D LookAxisVector = Value.Get<FVector2D>();
	DoLook(LookAxisVector.X, LookAxisVector.Y, /*bMouseInput*/ true);
}

void ACPlayerCharacter::LookGamepad(const FInputActionValue& Value)
{
	const FVector2D LookAxisVector = Value.Get<FVector2D>();
	DoLook(LookAxisVector.X, LookAxisVector.Y, /*bMouseInput*/ false);
}

void ACPlayerCharacter::SprintStart(const FInputActionValue& Value)
{
	DoSprintStart();
}

void ACPlayerCharacter::SprintEnd(const FInputActionValue& Value)
{
	DoSprintEnd();
}

void ACPlayerCharacter::Dodge(const FInputActionValue& Value)
{
	DoDodge();
}

void ACPlayerCharacter::DoMove(float Right, float Forward)
{
	if (GetController() != nullptr)
	{
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void ACPlayerCharacter::DoLook(float Yaw, float Pitch, bool bMouseInput)
{
	if (GetController() != nullptr && (!LockedComp || !LockedComp->GetLocked()))
	{
		// 每次现取设置单例，玩家在设置界面点应用后无需重进关卡即生效
		const UCGameUserSettings* Settings = UCGameUserSettings::GetActionDemoSettings();
		const float Sensitivity = Settings
			? FMath::Clamp(bMouseInput ? Settings->MouseSensitivity : Settings->GamepadLookSensitivity, 0.1f, 3.0f)
			: 1.0f;

		AddControllerYawInput(Yaw * Sensitivity);
		AddControllerPitchInput(Pitch * Sensitivity);
	}
}

void ACPlayerCharacter::DoJumpStart()
{
	if (GetAbilitySystemComponent())
	{
		GetAbilitySystemComponent()->TryActivateAbilitiesByTag(FGameplayTagContainer{CTags::Input::Jump});
	}
}

void ACPlayerCharacter::DoJumpEnd()
{
	StopJumping();
}

void ACPlayerCharacter::DashKeyPressed(const FInputActionValue& Value)
{
	bSprintPressed = true;
	bSprintHoldQualified = false;
	bCanDodge = true;
	GetWorldTimerManager().SetTimer(
		SprintTimerHandle,
		this,
		&ACPlayerCharacter::DoSprintStart,
		DodgeTime,
		false);
}

void ACPlayerCharacter::DashKeyReleased(const FInputActionValue& Value)
{
	GetWorldTimerManager().ClearTimer(SprintTimerHandle);
	bSprintPressed = false;
	bSprintHoldQualified = false;
	const bool bIsSprintingNow = MyMovementComponent ? MyMovementComponent->IsSprinting() : false;
	if (MyMovementComponent && !bIsSprintingNow && bCanDodge)
	{
		DoDodge();
	}
	else
	{
		UE_LOG(LogTemp, Display, TEXT("[DODGE-DBG] DashKeyReleased skip DoDodge: sprinting=%d bCanDodge=%d moveComp=%d"),
			bIsSprintingNow ? 1 : 0, bCanDodge ? 1 : 0, MyMovementComponent ? 1 : 0);
		DoSprintEnd();
	}
}

void ACPlayerCharacter::Locked()
{
	// 死亡后保留视角但禁止锁定交互
	if (!GetAlive())
	{
		UE_LOG(LogTemp, Warning, TEXT("[LOCK-DBG] Input Locked() fired but ALIVE=0, ignored"));
		return;
	}

	if (LockedComp)
	{
		UE_LOG(LogTemp, Warning, TEXT("[LOCK-DBG] Input Locked() fired: currentLocked=%d"),
			LockedComp->GetLocked() ? 1 : 0);
		const bool bNewLock = !LockedComp->GetLocked();
		DoLocked(bNewLock);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[LOCK-DBG] Input Locked() fired but LockedComp is NULL"));
	}
}

void ACPlayerCharacter::SwitchTarget(const FInputActionValue& Value)
{
	// 死亡后保留视角但禁止切换目标
	if (!GetAlive()) return;

	FVector2D SwitchAxisVector = Value.Get<FVector2D>();
	if (LockedComp)
	{
		LockedComp->DoSwitchTarget(SwitchAxisVector);
	}
}

void ACPlayerCharacter::SwitchTargetMouse(const FInputActionInstance& InputInstance)
{
	// 死亡后保留视角但禁止切换目标
	if (!GetAlive()) return;

	if (LockedComp)
	{
		// Mouse2D 增量是每帧原始像素、无死区无缩放：1~2px 手抖经 GetSafeNormal 会变满强度方向指令，
		// 必须先进累积器（阈值+衰减）过滤掉抖动，有意的甩动/持续拖动才触发切换
		LockedComp->AccumulateSwitchInput(InputInstance.GetValue().Get<FVector2D>());
	}
}

void ACPlayerCharacter::NormalAttack()
{
	if (CombatComp)
	{
		CombatComp->NormalAttack();
	}
}

void ACPlayerCharacter::WaveAttack()
{
	DoWaveAttack();
}

void ACPlayerCharacter::DoWaveAttack()
{
	if (CombatComp)
	{
		CombatComp->WaveAttack();
	}
}

void ACPlayerCharacter::DoDrinkHpPotion()
{
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->TryActivateAbilitiesByTag(FGameplayTagContainer{CTags::Input::DrinkHpPotion});
	}
}

void ACPlayerCharacter::DoDrinkManaPotion()
{
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->TryActivateAbilitiesByTag(FGameplayTagContainer{CTags::Input::DrinkManaPotion});
	}
}

void ACPlayerCharacter::SetDrinkingPotion(const bool bNew)
{
	if (bDrinkingPotion == bNew)
	{
		return;
	}

	// 服务器置位/清除，复制到各端（CMC 拉模型直读，无需 OnRep 回调）
	bDrinkingPotion = bNew;
}

void ACPlayerCharacter::SetPotionVisual(UStaticMesh* InMesh, const FTransform& InTransform)
{
	// 服务器写入（喝药 GA 激活时调用，先于 PlayMontageAndWait），复制包先于蒙太奇到达各端
	CurrentBottleMesh = InMesh;
	CurrentBottleTransform = InTransform;

	// standalone/listen server 上 OnRep 不自动执行，服务器本地立即应用
	OnRep_PotionVisual();
}

void ACPlayerCharacter::OnRep_PotionVisual()
{
	ApplyPotionVisualToComponent();
}

void ACPlayerCharacter::ApplyPotionVisualToComponent()
{
	if (!PotionMeshComponent)
	{
		return;
	}

	PotionMeshComponent->SetStaticMesh(CurrentBottleMesh);
	PotionMeshComponent->SetRelativeTransform(CurrentBottleTransform);
}

void ACPlayerCharacter::SetPotionMeshVisible(const bool bVisible)
{
	// 组件默认 SetHiddenInGame(true)（bVisible 恒 true），显隐必须走同一开关才生效——
	// SetVisibility(true) 救不回 bHiddenInGame=true 的隐藏（双门闩：bVisible && !bHiddenInGame）
	if (PotionMeshComponent)
	{
		PotionMeshComponent->SetHiddenInGame(!bVisible);
	}
}

void ACPlayerCharacter::AddAttackMode()
{
	if (CombatComp)
	{
		CombatComp->AddAttackMode();
	}
}

void ACPlayerCharacter::SubAttackMode()
{
	if (CombatComp)
	{
		CombatComp->SubAttackMode();
	}
}

void ACPlayerCharacter::HeavyAttack()
{
	if (CombatComp)
	{
		CombatComp->HeavyAttack();
	}
}

void ACPlayerCharacter::HeavyAttackEnd()
{
	if (CombatComp)
	{
		CombatComp->HeavyAttackEnd();
	}
}

void ACPlayerCharacter::SetLockedMovement(const bool Value)
{
	if (MyMovementComponent)
	{
		MyMovementComponent->SetLockedMovement(Value);
	}

	if (Value)
	{
		// 静止状态下进入锁定，延迟 TurnInPlaceDelay 秒后再执行转身面向目标（给镜头平滑过渡留出缓冲）
		ScheduleTurnInPlace(TurnInPlaceDelay);
	}
	else
	{
		// 解除锁定，取消等待中的转身，并停止正在执行的转身
		CancelTurnInPlaceTimer();
		StopTurnInPlace(0.15f);
	}
}

void ACPlayerCharacter::DoDodge()
{
	CancelTurnInPlaceTimer();
	StopTurnInPlace(0.1f);
	// UE_LOG(LogTemp, Display, TEXT("Dodge"));
	if (CombatComp)
	{
		CombatComp->DoDodge();
	}
}

void ACPlayerCharacter::DoSprint()
{
	if (MyMovementComponent)
	{
		if (!MyMovementComponent->IsSprinting())
		{
			DoSprintStart();
		}
		else
		{
			DoSprintEnd();
		}
	}
}

void ACPlayerCharacter::DoSprintStart()
{
	CancelTurnInPlaceTimer();
	StopTurnInPlace(0.15f);
	bSprintHoldQualified = true;
	bCanDodge = false;

	bool bSprintActivated = false;
	if (GetAbilitySystemComponent())
	{
		bSprintActivated = GetAbilitySystemComponent()->TryActivateAbilitiesByTag(FGameplayTagContainer(CTags::Input::Sprint));
	}
	UE_LOG(LogTemp, Display, TEXT("[DODGE-DBG] DoSprintStart timer fired: bCanDodge->0 sprintActivated=%d"), bSprintActivated ? 1 : 0);
}

void ACPlayerCharacter::DoSprintEnd()
{
	if (GetAbilitySystemComponent())
	{
		FGameplayEventData Payload;
		Payload.EventTag = CTags::Input::State::Complete;
		Payload.Instigator = this;
		Payload.Target = this;
		GetAbilitySystemComponent()->HandleGameplayEvent(CTags::Input::State::Complete, &Payload);
	}
}

void ACPlayerCharacter::ToggleWalkMode()
{
	// 死亡后仅保留视角：不响应行走模式切换
	if (!GetAlive()) return;

	if (MyMovementComponent)
	{
		// 冲刺优先级更高：行走模式开启时按冲刺仍为冲刺速度，松开回到行走速度（见 GetTargetMaxSpeed）
		MyMovementComponent->SetWantsToWalk(!MyMovementComponent->IsWalkMode());
	}
}

void ACPlayerCharacter::DoLocked(const bool Value)
{
	if (!LockedComp) return;
	LockedComp->HandleLocked(Value);
}

void ACPlayerCharacter::ScheduleTurnInPlace(float Delay)
{
	CancelTurnInPlaceTimer();

	if (!IsLocallyControlled() || GetController() == nullptr || !GetIsLocked()) return;

	const float Speed2D = GetVelocity().Size2D();
	const bool bIsFalling = GetCharacterMovement() ? GetCharacterMovement()->IsFalling() : false;
	if (bHasMoveInput || Speed2D > 10.0f || bIsFalling)
	{
		return;
	}

	GetWorldTimerManager().SetTimer(
		TurnInPlaceTimerHandle,
		this,
		&ACPlayerCharacter::OnTurnInPlaceTimerElapsed,
		Delay,
		false
	);
}

void ACPlayerCharacter::CancelTurnInPlaceTimer()
{
	GetWorldTimerManager().ClearTimer(TurnInPlaceTimerHandle);
}

void ACPlayerCharacter::OnTurnInPlaceTimerElapsed()
{
	TryTriggerTurnInPlace();
}

void ACPlayerCharacter::UpdateTurnInPlace(float DeltaTime)
{
	if (!bIsTurningInPlace) return;

	// 1. 蒙太奇转身状态退出判定
	UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	const bool bIsMontagePlaying = AnimInst && TurnInPlaceMontage && AnimInst->Montage_IsPlaying(TurnInPlaceMontage);

	if (!bIsMontagePlaying)
	{
		bIsTurningInPlace = false;
	}
}

bool ACPlayerCharacter::TryTriggerTurnInPlace()
{
	// 死亡后不再触发原地转身蒙太奇（防止顶掉死亡表现）
	if (!GetAlive()) return false;

	if (!IsLocallyControlled() || GetController() == nullptr || !GetIsLocked() || !TurnInPlaceMontage) return false;

	// 正在移动、空中、或正在播放其他蒙太奇时不触发
	const float Speed2D = GetVelocity().Size2D();
	const bool bIsFalling = GetCharacterMovement() ? GetCharacterMovement()->IsFalling() : false;
	if (bHasMoveInput || Speed2D > 10.0f || bIsFalling) return false;

	UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInst || AnimInst->IsAnyMontagePlaying()) return false;

	// 计算控制朝向（相机/锁定方向）与当前 Actor 朝向的 Yaw 偏角 [-180, 180]
	const FRotator ControlRot = GetController()->GetControlRotation();
	const FRotator ActorRot = GetActorRotation();
	const float YawOffset = FRotator::NormalizeAxis(ControlRot.Yaw - ActorRot.Yaw);
	const float AbsYaw = FMath::Abs(YawOffset);

	// 偏角过小（<= TurnThresholdAngle，通常为45°）：不触发大角度蒙太奇转身
	if (AbsYaw <= TurnThresholdAngle)
	{
		return false;
	}

	// 根据偏角判断跳转的目标 Section
	FName TargetSectionName = NAME_None;
	if (YawOffset > TurnThresholdAngle && YawOffset <= 135.0f)
	{
		TargetSectionName = FName(TEXT("Turn_90_R"));
	}
	else if (YawOffset < -TurnThresholdAngle && YawOffset >= -135.0f)
	{
		TargetSectionName = FName(TEXT("Turn_90_L"));
	}
	else if (YawOffset > 135.0f)
	{
		TargetSectionName = FName(TEXT("Turn_180_R"));
	}
	else if (YawOffset < -135.0f)
	{
		TargetSectionName = FName(TEXT("Turn_180_L"));
	}

	if (TargetSectionName != NAME_None)
	{
		const float Duration = PlayAnimMontage(TurnInPlaceMontage, 1.0f, TargetSectionName);
		if (Duration > 0.0f)
		{
			bIsTurningInPlace = true;
			TurnTargetRotation = FRotator(0.f, ControlRot.Yaw, 0.f);

			// 客户端发送 Server RPC，由服务端 Multicast 广播给所有端同步播放对应 Section
			if (HasAuthority())
			{
				MulticastPlayTurnSection(TargetSectionName);
			}
			else
			{
				ServerPlayTurnSection(TargetSectionName);
			}

			return true;
		}
	}

	return false;
}

void ACPlayerCharacter::ServerPlayTurnSection_Implementation(FName SectionName)
{
	MulticastPlayTurnSection(SectionName);
}

void ACPlayerCharacter::MulticastPlayTurnSection_Implementation(FName SectionName)
{
	// 本地控制端已经在触发时本地播放过了，避免 Multicast 回包时重复播放打断已播放的帧
	if (!IsLocallyControlled() && TurnInPlaceMontage && SectionName != NAME_None)
	{
		PlayAnimMontage(TurnInPlaceMontage, 1.0f, SectionName);
		bIsTurningInPlace = true;
	}
}

void ACPlayerCharacter::ServerStopTurnInPlace_Implementation(float BlendOutTime)
{
	MulticastStopTurnInPlace(BlendOutTime);
}

void ACPlayerCharacter::MulticastStopTurnInPlace_Implementation(float BlendOutTime)
{
	if (!IsLocallyControlled())
	{
		if (TurnInPlaceMontage)
		{
			StopAnimMontage(TurnInPlaceMontage);
		}
		bIsTurningInPlace = false;
	}
}

void ACPlayerCharacter::StopTurnInPlace(float BlendOutTime)
{
	if (bIsTurningInPlace)
	{
		if (TurnInPlaceMontage)
		{
			StopAnimMontage(TurnInPlaceMontage);
		}
		bIsTurningInPlace = false;

		// 仅本地控制端发送停止 RPC 给其他端
		if (IsLocallyControlled())
		{
			if (HasAuthority())
			{
				MulticastStopTurnInPlace(BlendOutTime);
			}
			else
			{
				ServerStopTurnInPlace(BlendOutTime);
			}
		}
	}
}

void ACPlayerCharacter::SwitchAttackMode(int32 NewMode)
{
	if (CombatComp)
	{
		CombatComp->SwitchAttackMode(NewMode);
	}
}

int32 ACPlayerCharacter::GetCurAtkMode() const
{
	return CombatComp ? CombatComp->GetCurAtkMode() : 0;
}

void ACPlayerCharacter::PlayHeavyChargeLoopFXLocal(UNiagaraSystem* LoopVFX, USoundBase* LoopSound, FName SocketName)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	StopHeavyChargeLoopFXLocal();

	USkeletalMeshComponent* MeshComp = GetMesh();
	if (LoopVFX && MeshComp)
	{
		ActiveHeavyChargeVFX = UNiagaraFunctionLibrary::SpawnSystemAttached(
			LoopVFX, MeshComp, SocketName,
			FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);
	}
	if (LoopSound && MeshComp)
	{
		ActiveHeavyChargeAudio = UGameplayStatics::SpawnSoundAttached(
			LoopSound, MeshComp, SocketName,
			FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset,
			/*bStopWhenAttachedToDestroyed=*/true);
	}
}

void ACPlayerCharacter::StopHeavyChargeLoopFXLocal()
{
	if (IsValid(ActiveHeavyChargeVFX))
	{
		ActiveHeavyChargeVFX->Deactivate();
	}
	ActiveHeavyChargeVFX = nullptr;

	if (IsValid(ActiveHeavyChargeAudio))
	{
		ActiveHeavyChargeAudio->FadeOut(0.15f, 0.0f);
	}
	ActiveHeavyChargeAudio = nullptr;
}

void ACPlayerCharacter::PlayHeavyMaxChargeFXLocal(UNiagaraSystem* FlashVFX, USoundBase* FlashSound, FName SocketName)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	USkeletalMeshComponent* MeshComp = GetMesh();
	if (FlashVFX && MeshComp)
	{
		UNiagaraFunctionLibrary::SpawnSystemAttached(
			FlashVFX, MeshComp, SocketName,
			FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);
	}
	if (FlashSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, FlashSound, GetActorLocation());
	}
}

void ACPlayerCharacter::MulticastStartHeavyChargeFX_Implementation(UNiagaraSystem* LoopVFX, USoundBase* LoopSound, FName SocketName)
{
	// 预测客户端已在本地即时起播，跳过二次播放；主机与远端队友正常执行
	if (GetNetMode() == NM_DedicatedServer || (IsLocallyControlled() && !HasAuthority()))
	{
		return;
	}
	PlayHeavyChargeLoopFXLocal(LoopVFX, LoopSound, SocketName);
}

void ACPlayerCharacter::MulticastStopHeavyChargeFX_Implementation()
{
	if (GetNetMode() == NM_DedicatedServer || (IsLocallyControlled() && !HasAuthority()))
	{
		return;
	}
	StopHeavyChargeLoopFXLocal();
}

void ACPlayerCharacter::MulticastPlayHeavyMaxChargeFX_Implementation(UNiagaraSystem* FlashVFX, USoundBase* FlashSound, FName SocketName)
{
	if (GetNetMode() == NM_DedicatedServer || (IsLocallyControlled() && !HasAuthority()))
	{
		return;
	}
	PlayHeavyMaxChargeFXLocal(FlashVFX, FlashSound, SocketName);
}
