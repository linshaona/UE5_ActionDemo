// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/CPlayerCharacter.h"

#include "EnhancedInputComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/CLockedTargetComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"


// Sets default values
ACPlayerCharacter::ACPlayerCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
		
	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them
	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
}

// Called when the game starts or when spawned
void ACPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();
	
	TargetSpeed = WalkSpeed;
	
	LockedComp = FindComponentByClass<UCLockedTargetComponent>();
}

// Called every frame
void ACPlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	
	HandleShiftSwitchInterp(DeltaTime);
	
	
}

// Called to bind functionality to input
void ACPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ThisClass::Move);
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Completed, this, &ThisClass::MoveEnd);//for gamepad
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &ThisClass::Look);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ThisClass::Look);
		
		//Dodge & Sprint （keyboard）
		EnhancedInputComponent->BindAction(DodgeOrSprintAction, ETriggerEvent::Started, this, &ThisClass::DashKeyPressed);
		EnhancedInputComponent->BindAction(DodgeOrSprintAction, ETriggerEvent::Completed, this, &ThisClass::DashKeyReleased);
		
		//Dodge
		EnhancedInputComponent->BindAction(DodgeAction, ETriggerEvent::Started, this, &ThisClass::Dodge);
		
		//Sprint
		EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &ThisClass::DoSprint);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void ACPlayerCharacter::Move(const FInputActionValue& Value)
{
	MovementVector = Value.Get<FVector2D>();
	
	bHasMoveInput = !MovementVector.IsNearlyZero();
	
	if(bSprintPressed && bHasMoveInput)
	{
		DoSprintStart();
	}

	
	/*UE_LOG(LogTemp, Warning, TEXT("Move: X=%f Y=%f"), 
	MovementVector.X, MovementVector.Y);*/
	/*if (LockedComp->GetLocked())
	{
		DoLockedMove(MovementVector.X, MovementVector.Y);
	}
	else
	{
		DoMove(MovementVector.X, MovementVector.Y);
	}*/
	DoMove(MovementVector.X,MovementVector.Y);
}

void ACPlayerCharacter::MoveEnd()
{
	bHasMoveInput = false;

	if(bIsSprinting)
	{
		DoSprintEnd();
	}
}

void ACPlayerCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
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
		// find out which way is forward
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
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
	if (GetController() != nullptr&&!LockedComp->GetLocked())
	{
		// add yaw and pitch input to controller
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
	
	Jump();
}

void ACPlayerCharacter::DoJumpEnd()
{
	
	StopJumping();
}


void ACPlayerCharacter::DashKeyPressed(const FInputActionValue& Value)
{

	//timer计时器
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
	//清除timer
	bSprintPressed = false;
	GetWorldTimerManager().ClearTimer(SprintTimerHandle);
	
	if (!bIsSprinting)
	{
		DoDodge();
	}
	else
	{
		DoSprintEnd();
	}
	
}

void ACPlayerCharacter::HandleShiftSwitchInterp(float DeltaTime) const
{
	float CurrentSpeed =
	 GetCharacterMovement()->MaxWalkSpeed;

	float NewSpeed = FMath::FInterpTo(
		CurrentSpeed,
		TargetSpeed,
		DeltaTime,
		SpeedSwitchInterpRate
	);

	GetCharacterMovement()->MaxWalkSpeed = NewSpeed;
	//UE_LOG(LogTemp, Warning, TEXT("NewSpeed: %f"), NewSpeed);
}

void ACPlayerCharacter::DoDodge()
{
	UE_LOG(LogTemp,Display, TEXT(" Dodge"));
}

void ACPlayerCharacter::DoSprint()
{
	if (!bIsSprinting)
	{
		DoSprintStart();
	}
	else
	{
		DoSprintEnd();
	}
}

void ACPlayerCharacter::DoSprintStart()
{	
	bIsSprinting = true;
	//bSprintPressed = true;
	TargetSpeed = SprintSpeed;
	//UE_LOG(LogTemp,Display, TEXT(" Sprint Start"));
}

void ACPlayerCharacter::DoSprintEnd()
{
	//bSprintPressed = false;
	bIsSprinting = false;
	TargetSpeed = WalkSpeed;
	//UE_LOG(LogTemp,Display, TEXT(" Sprint End"));
}

void ACPlayerCharacter::DoLocked()
{
	
}




