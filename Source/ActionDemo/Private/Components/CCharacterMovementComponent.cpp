// make by linshao

#include "Components/CCharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "Character/CPlayerCharacter.h"

// ----------------------------------------------------------------------------------
// FSavedMove_ActionDemo
// ----------------------------------------------------------------------------------
void FSavedMove_ActionDemo::Clear()
{
	Super::Clear();
	bSavedWantsToSprint = 0;
	bSavedWantsToWalk = 0;
}

uint8 FSavedMove_ActionDemo::GetCompressedFlags() const
{
	uint8 Result = Super::GetCompressedFlags();

	if (bSavedWantsToSprint)
	{
		Result |= FLAG_Custom_0;
	}

	// 行走模式走 FLAG_Custom_1（引擎提供 Custom_0~3，冲刺已占 Custom_0）
	if (bSavedWantsToWalk)
	{
		Result |= FLAG_Custom_1;
	}

	return Result;
}

bool FSavedMove_ActionDemo::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* Character, float MaxDelta) const
{
	if (bSavedWantsToSprint != ((FSavedMove_ActionDemo*)NewMove.Get())->bSavedWantsToSprint)
	{
		return false;
	}

	if (bSavedWantsToWalk != ((FSavedMove_ActionDemo*)NewMove.Get())->bSavedWantsToWalk)
	{
		return false;
	}

	return Super::CanCombineWith(NewMove, Character, MaxDelta);
}

void FSavedMove_ActionDemo::SetMoveFor(ACharacter* Character, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(Character, InDeltaTime, NewAccel, ClientData);

	if (UCCharacterMovementComponent* CharMov = Cast<UCCharacterMovementComponent>(Character->GetCharacterMovement()))
	{
		bSavedWantsToSprint = CharMov->bWantsToSprint;
		bSavedWantsToWalk = CharMov->bWantsToWalk;
	}
}

void FSavedMove_ActionDemo::PrepMoveFor(ACharacter* Character)
{
	Super::PrepMoveFor(Character);

	if (UCCharacterMovementComponent* CharMov = Cast<UCCharacterMovementComponent>(Character->GetCharacterMovement()))
	{
		CharMov->bWantsToSprint = bSavedWantsToSprint;
		CharMov->bWantsToWalk = bSavedWantsToWalk;
	}
}

// ----------------------------------------------------------------------------------
// FNetworkPredictionData_Client_ActionDemo
// ----------------------------------------------------------------------------------
FSavedMovePtr FNetworkPredictionData_Client_ActionDemo::AllocateNewMove()
{
	return FSavedMovePtr(new FSavedMove_ActionDemo());
}

// ----------------------------------------------------------------------------------
// UCCharacterMovementComponent
// ----------------------------------------------------------------------------------
UCCharacterMovementComponent::UCCharacterMovementComponent()
{
	PrimaryComponentTick.bCanEverTick = true;

	bWantsToSprint = false;
	bWantsToWalk = false;
	MaxWalkSpeed = WalkSpeed;

	JumpZVelocity = 500.f;
	AirControl = 0.35f;
	MinAnalogWalkSpeed = 20.f;
	BrakingDecelerationWalking = 1500.0f;
	BrakingDecelerationFalling = 1500.0f;

	bOrientRotationToMovement = true;
	RotationRate = FRotator(0.0f, 500.0f, 0.0f);
	MaxAcceleration = 1200.f;
	GroundFriction = 8.f;

	// ----------------------------------------------------------------------------------
	// 根运动 (Root Motion) 网络预测与平滑配置
	// ----------------------------------------------------------------------------------
	bIgnoreClientMovementErrorChecksAndCorrection = false;
	bAllowPhysicsRotationDuringAnimRootMotion = false;
}

void UCCharacterMovementComponent::BeginPlay()
{
	Super::BeginPlay();
	
}

void UCCharacterMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                                 FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

FNetworkPredictionData_Client* UCCharacterMovementComponent::GetPredictionData_Client() const
{
	check(PawnOwner != nullptr);

	if (!ClientPredictionData)
	{
		UCCharacterMovementComponent* MutableThis = const_cast<UCCharacterMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FNetworkPredictionData_Client_ActionDemo(*this);
	}

	return ClientPredictionData;
}

void UCCharacterMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);

	bWantsToSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
	bWantsToWalk = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;
}

void UCCharacterMovementComponent::OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation,
	const FVector& OldVelocity)
{
	Super::OnMovementUpdated(DeltaSeconds, OldLocation, OldVelocity);

	if (MovementMode == MOVE_Walking || MovementMode == MOVE_NavWalking)
	{
		// 实现冲刺平滑插值
		const float TargetSpeed = GetTargetMaxSpeed();
		if (!FMath::IsNearlyEqual(MaxWalkSpeed, TargetSpeed, 1.f))
		{
			// 使用 FInterpTo 实现平滑过渡
			MaxWalkSpeed = FMath::FInterpTo(MaxWalkSpeed, TargetSpeed, DeltaSeconds, SpeedInterpSpeed);
		}
	}
}

float UCCharacterMovementComponent::GetTargetMaxSpeed() const
{
	// 冲刺优先于行走模式：行走中按冲刺仍加速到冲刺速度，松开冲刺回到行走速度
	if (bWantsToSprint)
	{
		return SprintSpeed;
	}

	return bWantsToWalk ? WalkModeSpeed : WalkSpeed;
}

float UCCharacterMovementComponent::GetMaxSpeed() const
{
	return Super::GetMaxSpeed();
}


void UCCharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	UpdateRotationMode();
}

void UCCharacterMovementComponent::UpdateRotationMode()
{
	RotationRate = FRotator(0.f, TurnRotationRate, 0.f);

	ACPlayerCharacter* PlayerChar = Cast<ACPlayerCharacter>(GetCharacterOwner());
	const bool bTurningInPlace = PlayerChar && PlayerChar->GetIsTurningInPlace();
	const bool bIsMoving = (Velocity.Size2D() > 10.0f) || (PlayerChar && PlayerChar->GetHasMoveInput());

	if (bWantsToSprint)
	{
		// 只要 bWantsToSprint == true（无论是否锁定），自动让角色面向运动方向
		bOrientRotationToMovement = true;
		bUseControllerDesiredRotation = false;
	}
	else if (bIsLocked)
	{
		// 只有在锁定且在移动（且未在转身）时，才开启 CMC 自动对准敌人
		// 静止状态下关闭自动旋转，交由原地转身逻辑处理
		if (bIsMoving && !bTurningInPlace)
		{
			bOrientRotationToMovement = false;
			bUseControllerDesiredRotation = true;
		}
		else
		{
			bOrientRotationToMovement = false;
			bUseControllerDesiredRotation = false;
		}
	}
	else
	{
		// 默认自由移动（或原地转身期间）
		bOrientRotationToMovement = !bTurningInPlace;
		bUseControllerDesiredRotation = false;
	}
}

void UCCharacterMovementComponent::SetLockedMovement(const bool Value)
{
	bIsLocked = Value;
	UpdateRotationMode();
}
