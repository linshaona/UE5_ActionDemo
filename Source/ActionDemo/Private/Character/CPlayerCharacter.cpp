// Fill out your copyright notice in the Description page of Project Settings.

#include "Character/CPlayerCharacter.h"

#include "EnhancedInputComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/CLockedTargetComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimInstance.h"

// Sets default values
ACPlayerCharacter::ACPlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UCCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	MyMovementComponent = Cast<UCCharacterMovementComponent>(GetCharacterMovement());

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

	bReplicates = true;
	bUseControllerRotationYaw = false;
}

// Called when the game starts or when spawned
void ACPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	LockedComp = FindComponentByClass<UCLockedTargetComponent>();
	if (LockedComp)
	{
		LockedComp->OnLockStateChanged.AddDynamic(this, &ACPlayerCharacter::SetLockedMovement);
	}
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

	// 检测运动 -> 静止的瞬间（仅在锁定状态下检测并触发延迟转身对齐目标）
	const float Speed2D = GetVelocity().Size2D();
	const bool bIsCurrentlyMoving = bHasMoveInput || (Speed2D > 10.0f);

	if (bWasMoving && !bIsCurrentlyMoving && GetIsLocked())
	{
		ScheduleTurnInPlace(TurnInPlaceDelay);
	}
	bWasMoving = bIsCurrentlyMoving;

	// 处理原地转向（蒙太奇转身或小角度平滑过渡）的旋转插值
	if (bIsTurningInPlace || bIsAligningSmallAngle)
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
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ThisClass::Move);
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Completed, this, &ThisClass::MoveEnd); // for gamepad
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &ThisClass::Look);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ThisClass::Look);

		// Dodge & Sprint （keyboard）
		EnhancedInputComponent->BindAction(DodgeOrSprintAction, ETriggerEvent::Started, this, &ThisClass::DashKeyPressed);
		EnhancedInputComponent->BindAction(DodgeOrSprintAction, ETriggerEvent::Completed, this, &ThisClass::DashKeyReleased);

		// Dodge
		EnhancedInputComponent->BindAction(DodgeAction, ETriggerEvent::Started, this, &ThisClass::Dodge);

		// Sprint
		EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &ThisClass::DoSprint);

		// Lock
		EnhancedInputComponent->BindAction(LockAction, ETriggerEvent::Started, this, &ThisClass::Locked);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system."), *GetNameSafe(this));
	}
}

void ACPlayerCharacter::Move(const FInputActionValue& Value)
{
	MovementVector = Value.Get<FVector2D>();
	bHasMoveInput = !MovementVector.IsNearlyZero();

	// 玩家输入移动时立即取消等待的转身，并打断正在播放的原地转向蒙太奇
	if (bHasMoveInput)
	{
		CancelTurnInPlaceTimer();

		if (bIsTurningInPlace)
		{
			StopTurnInPlace(0.15f);
		}
	}

	if (bSprintPressed && bHasMoveInput)
	{
		DoSprintStart();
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

void ACPlayerCharacter::Look(const FInputActionValue& Value)
{
	FVector2D LookAxisVector = Value.Get<FVector2D>();
	DoLook(LookAxisVector.X, LookAxisVector.Y);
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

void ACPlayerCharacter::DoLockedMove(float Right, float Forward)
{
	if (GetController() != nullptr)
	{
		
	}
}

void ACPlayerCharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr && (!LockedComp || !LockedComp->GetLocked()))
	{
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void ACPlayerCharacter::DoLockedLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr)
	{
	}
}

void ACPlayerCharacter::DoJumpStart()
{
	CancelTurnInPlaceTimer();
	StopTurnInPlace(0.1f);
	Jump();
}

void ACPlayerCharacter::DoJumpEnd()
{
	StopJumping();
}

void ACPlayerCharacter::DashKeyPressed(const FInputActionValue& Value)
{
	bSprintPressed = true;

	GetWorldTimerManager().SetTimer(
		SprintTimerHandle,
		this,
		&ACPlayerCharacter::DoSprintStart,
		DodgeTime,
		false);
}

void ACPlayerCharacter::DashKeyReleased(const FInputActionValue& Value)
{
	bSprintPressed = false;
	GetWorldTimerManager().ClearTimer(SprintTimerHandle);

	if (MyMovementComponent && !MyMovementComponent->IsSprinting())
	{
		DoDodge();
	}
	else
	{
		DoSprintEnd();
	}
}

void ACPlayerCharacter::Locked()
{
	if (LockedComp)
	{
		const bool bNewLock = !LockedComp->GetLocked();
		DoLocked(bNewLock);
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
	UE_LOG(LogTemp, Display, TEXT("Dodge"));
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

	if (MyMovementComponent)
	{
		MyMovementComponent->SetWantsToSprint(true);
	}
}

void ACPlayerCharacter::DoSprintEnd()
{
	if (MyMovementComponent)
	{
		MyMovementComponent->SetWantsToSprint(false);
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

	if (GetController() == nullptr || !GetIsLocked()) return;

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
	if (!bIsTurningInPlace && !bIsAligningSmallAngle) return;

	// 平滑插值胶囊体朝向至目标角度（小角度插值速度更快）
	const FRotator CurrentRot = GetActorRotation();
	const float InterpSpeed = bIsAligningSmallAngle ? 12.0f : TurnInterpSpeed;
	const FRotator NewRot = FMath::RInterpTo(CurrentRot, TurnTargetRotation, DeltaTime, InterpSpeed);
	//SetActorRotation(FRotator(0.f, NewRot.Yaw, 0.f));

	const float RemainingYawDiff = FMath::Abs(FRotator::NormalizeAxis(TurnTargetRotation.Yaw - NewRot.Yaw));

	// 1. 蒙太奇转身状态退出判定
	if (bIsTurningInPlace)
	{
		UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
		const bool bIsMontagePlaying = AnimInst && (
			(AM_Turn_90_L && AnimInst->Montage_IsPlaying(AM_Turn_90_L)) ||
			(AM_Turn_90_R && AnimInst->Montage_IsPlaying(AM_Turn_90_R)) ||
			(AM_Turn_180_L && AnimInst->Montage_IsPlaying(AM_Turn_180_L)) ||
			(AM_Turn_180_R && AnimInst->Montage_IsPlaying(AM_Turn_180_R))
		);

		if (!bIsMontagePlaying || RemainingYawDiff < 1.0f)
		{
			bIsTurningInPlace = false;
		}
	}

	// 2. 小角度平滑插值完成判定
	if (bIsAligningSmallAngle && RemainingYawDiff < 1.0f)
	{
		bIsAligningSmallAngle = false;
	}
}

bool ACPlayerCharacter::TryTriggerTurnInPlace()
{
	if (GetController() == nullptr || !GetIsLocked()) return false;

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

	// 1. 极小偏角（< 5度）：视为已经对齐，不做任何处理
	if (AbsYaw < 5.0f)
	{
		return false;
	}

	// 2. 小角度偏角 [5° ~ TurnThresholdAngle (通常为45°)]：不播蒙太奇，采用平滑快速插值微调
	if (AbsYaw <= TurnThresholdAngle)
	{
		bIsAligningSmallAngle = true;
		TurnTargetRotation = FRotator(0.f, ControlRot.Yaw, 0.f);
		return true;
	}

	// 3. 大角度偏角 [> 45°]：播放对应的 90度 / 180度 蒙太奇
	UAnimMontage* MontageToPlay = nullptr;

	if (YawOffset > TurnThresholdAngle && YawOffset <= 135.0f)
	{
		MontageToPlay = AM_Turn_90_R;
	}
	else if (YawOffset < -TurnThresholdAngle && YawOffset >= -135.0f)
	{
		MontageToPlay = AM_Turn_90_L;
	}
	else if (YawOffset > 135.0f)
	{
		MontageToPlay = AM_Turn_180_R;
	}
	else if (YawOffset < -135.0f)
	{
		MontageToPlay = AM_Turn_180_L;
	}

	if (MontageToPlay)
	{
		const float Duration = PlayAnimMontage(MontageToPlay);
		if (Duration > 0.0f)
		{
			bIsTurningInPlace = true;
			TurnTargetRotation = FRotator(0.f, ControlRot.Yaw, 0.f);
			return true;
		}
	}

	return false;
}

void ACPlayerCharacter::StopTurnInPlace(float BlendOutTime)
{
	bIsAligningSmallAngle = false;

	if (bIsTurningInPlace)
	{
		UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
		if (AnimInst)
		{
			if (AM_Turn_90_L && AnimInst->Montage_IsPlaying(AM_Turn_90_L)) AnimInst->Montage_Stop(BlendOutTime, AM_Turn_90_L);
			if (AM_Turn_90_R && AnimInst->Montage_IsPlaying(AM_Turn_90_R)) AnimInst->Montage_Stop(BlendOutTime, AM_Turn_90_R);
			if (AM_Turn_180_L && AnimInst->Montage_IsPlaying(AM_Turn_180_L)) AnimInst->Montage_Stop(BlendOutTime, AM_Turn_180_L);
			if (AM_Turn_180_R && AnimInst->Montage_IsPlaying(AM_Turn_180_R)) AnimInst->Montage_Stop(BlendOutTime, AM_Turn_180_R);
		}
		bIsTurningInPlace = false;
	}
}
