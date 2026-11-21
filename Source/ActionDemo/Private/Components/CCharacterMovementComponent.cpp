// make by linshao

#include "Components/CCharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Character/CPlayerCharacter.h"
#include "Character/CBaseCharacter.h"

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
	RestoreDodgePawnCollisionWhenClear();
}

void UCCharacterMovementComponent::BeginDodgePawnCollisionOverride()
{
	UCapsuleComponent* Capsule = CharacterOwner ? CharacterOwner->GetCapsuleComponent() : nullptr;
	if (!Capsule)
	{
		return;
	}

	if (!SavedDodgePawnResponse.IsSet())
	{
		SavedDodgePawnResponse = Capsule->GetCollisionResponseToChannel(ECC_Pawn);
	}
	bDodgePawnCollisionOverrideActive = true;
	Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
}

void UCCharacterMovementComponent::EndDodgePawnCollisionOverride()
{
	bDodgePawnCollisionOverrideActive = false;
	RestoreDodgePawnCollisionWhenClear();
}

void UCCharacterMovementComponent::RestoreDodgePawnCollisionWhenClear(TArray<FOverlapResult>* BlockingPawns)
{
	if (bDodgePawnCollisionOverrideActive || !SavedDodgePawnResponse.IsSet())
	{
		return;
	}

	UCapsuleComponent* Capsule = CharacterOwner ? CharacterOwner->GetCapsuleComponent() : nullptr;
	if (!Capsule || !Capsule->IsQueryCollisionEnabled()
		|| Capsule->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Ignore)
	{
		// Ragdoll or a profile change has already taken ownership of collision.
		SavedDodgePawnResponse.Reset();
		return;
	}

	const ECollisionResponse PreviousResponse = SavedDodgePawnResponse.GetValue();
	UWorld* World = GetWorld();
	if (PreviousResponse == ECR_Block && World)
	{
		FCollisionResponseContainer Responses(ECR_Ignore);
		Responses.SetResponse(ECC_Pawn, ECR_Block);
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(RestoreDodgePawnCollision), false, CharacterOwner);
		FCollisionResponseParams UnusedResponses;
		Capsule->InitSweepCollisionParams(QueryParams, UnusedResponses);
		const FVector Position = Capsule->GetComponentLocation();
		const FQuat Rotation = Capsule->GetComponentQuat();
		const FCollisionShape Shape = Capsule->GetCollisionShape();
		const ECollisionChannel Channel = Capsule->GetCollisionObjectType();
		const FCollisionResponseParams PawnResponse(Responses);
		const bool bOverlaps = BlockingPawns
			? World->OverlapMultiByChannel(*BlockingPawns, Position, Rotation, Channel, Shape, QueryParams, PawnResponse)
			: World->OverlapBlockingTestByChannel(Position, Rotation, Channel, Shape, QueryParams, PawnResponse);
		if (bOverlaps)
		{
			return;
		}
	}

	SavedDodgePawnResponse.Reset();
	Capsule->SetCollisionResponseToChannel(ECC_Pawn, PreviousResponse);
}

bool UCCharacterMovementComponent::MoveUpdatedComponentImpl(const FVector& Delta, const FQuat& NewRotation,
	bool bSweep, FHitResult* OutHit, ETeleportType Teleport)
{
	if (!bSweep || Delta.IsNearlyZero() || bDodgePawnCollisionOverrideActive || !SavedDodgePawnResponse.IsSet())
	{
		return Super::MoveUpdatedComponentImpl(Delta, NewRotation, bSweep, OutHit, Teleport);
	}

	TArray<FOverlapResult> BlockingPawns;
	RestoreDodgePawnCollisionWhenClear(&BlockingPawns);
	if (!SavedDodgePawnResponse.IsSet())
	{
		return Super::MoveUpdatedComponentImpl(Delta, NewRotation, bSweep, OutHit, Teleport);
	}

	UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const FVector Start = Capsule->GetComponentLocation();
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(DodgeExitPawnSweep), false, CharacterOwner);
	FCollisionResponseParams UnusedResponses;
	Capsule->InitSweepCollisionParams(QueryParams, UnusedResponses);

	// A roll can end between the two capsule surfaces. Until they separate,
	// allow retreat and tangential motion but clip displacement into the blocker.
	FVector ExitDelta = Delta;
	TArray<FVector, TInlineAllocator<4>> ExitNormals;
	for (const FOverlapResult& Overlap : BlockingPawns)
	{
		const UPrimitiveComponent* Other = Overlap.GetComponent();
		if (Overlap.bBlockingHit && Other)
		{
			QueryParams.AddIgnoredComponent(Other);
			const FVector Away = (Start - Other->GetComponentLocation()).GetSafeNormal2D();
			ExitNormals.Add(Away);
			ExitDelta -= Away * FMath::Min(0.0, FVector::DotProduct(ExitDelta, Away));
		}
	}
	if (ExitNormals.ContainsByPredicate([&ExitDelta](const FVector& Away)
		{ return FVector::DotProduct(ExitDelta, Away) < -KINDA_SMALL_NUMBER; }))
	{
		// A later projection can reintroduce an inward component against another pawn.
		ExitDelta.X = ExitDelta.Y = 0.0;
	}

	// The existing contacts are the only exceptions during recovery. With the
	// capsule still ignoring Pawn at the physics level, sweep for any new contact.
	FCollisionResponseContainer Responses(ECR_Ignore);
	Responses.SetResponse(ECC_Pawn, ECR_Block);
	FHitResult PawnHit;
	const bool bHitPawn = !ExitDelta.IsNearlyZero() && GetWorld()->SweepSingleByChannel(PawnHit, Start, Start + ExitDelta,
		NewRotation, Capsule->GetCollisionObjectType(), Capsule->GetCollisionShape(), QueryParams, FCollisionResponseParams(Responses));
	if (bHitPawn)
	{
		ExitDelta *= PawnHit.Time;
	}
	FHitResult MoveHit;
	const bool bMoved = Super::MoveUpdatedComponentImpl(ExitDelta, NewRotation, bSweep, OutHit ? &MoveHit : nullptr, Teleport);
	if (OutHit)
	{
		*OutHit = bHitPawn && !MoveHit.bBlockingHit ? PawnHit : MoveHit;
	}
	RestoreDodgePawnCollisionWhenClear();
	return bMoved;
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
	// 喝药减速优先于一切挡位：喝药蒙太奇期间按冲刺不加速（魂类语义）
	// 状态载体 = 角色上 Replicated bDrinkingPotion（喝药 GA 服务器置位/EndAbility 全路径清除，
	// 与 IsBeingLaunched 同款"服务器置位、CMC 查询"先例）；速度回弹走 OnMovementUpdated 的插值
	if (const ACPlayerCharacter* PlayerChar = Cast<ACPlayerCharacter>(GetCharacterOwner()))
	{
		if (PlayerChar->IsDrinkingPotion())
		{
			return DrinkSpeed;
		}
	}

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
	ACPlayerCharacter* PlayerChar = Cast<ACPlayerCharacter>(GetCharacterOwner());

	// 击飞滞空期冻结胶囊自动旋转：击飞蒙太奇接管表现，OrientRotationToMovement 会让胶囊随速度
	// 方向原地掉头、锁定状态下 UseControllerDesiredRotation 会拧向镜头朝向，都破坏击飞观感
	if (ACBaseCharacter* BaseChar = Cast<ACBaseCharacter>(GetCharacterOwner()))
	{
		if (BaseChar->IsBeingLaunched())
		{
			bOrientRotationToMovement = false;
			bUseControllerDesiredRotation = false;
			return;
		}
	}

	RotationRate = FRotator(0.f, TurnRotationRate, 0.f);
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

// ----------------------------------------------------------------------------------
// [KnockupDiag] 垂直飞排查（验收通过后移除）
// ----------------------------------------------------------------------------------
void UCCharacterMovementComponent::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	const FVector PreVel = Velocity;

	Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);

	// 仅滞空且水平速度单帧骤降(>50%)时打印：正常跳跃/走跑不触发，只有丢水平分量的帧会命中
	if (MovementMode == MOVE_Falling && PreVel.Size2D() > 100.f && Velocity.Size2D() < PreVel.Size2D() * 0.5f)
	{
		FString RmSources;
		for (const TSharedPtr<FRootMotionSource>& Src : CurrentRootMotion.RootMotionSources)
		{
			if (Src.IsValid())
			{
				RmSources += FString::Printf(TEXT("%s(id=%u,t=%.2f) "), *Src->InstanceName.ToString(), Src->LocalID, Src->StartTime);
			}
		}

		UE_LOG(LogTemp, Warning,
			TEXT("[KnockupDiag] %s CalcVelocity水平骤降: (%.0f,%.0f)->(%.0f,%.0f) dt=%.3f 入参Friction=%.2f Braking=%.0f | animRM=%d overrideRM=%d additiveRM=%d RM源=[%s] | reqVel=%d(%.0f,%.0f) accel=(%.0f,%.0f) | MaxSpeed=%.0f MaxWalk=%.0f | brakeFall=%.0f latFric=%.2f fricFac=%.2f sepBrk=%d brkFric=%.2f airCtl=%.2f"),
			*GetNameSafe(CharacterOwner),
			PreVel.X, PreVel.Y, Velocity.X, Velocity.Y, DeltaTime, Friction, BrakingDeceleration,
			HasAnimRootMotion() ? 1 : 0,
			CurrentRootMotion.HasOverrideVelocity() ? 1 : 0,
			CurrentRootMotion.HasAdditiveVelocity() ? 1 : 0,
			*RmSources,
			bHasRequestedVelocity ? 1 : 0, RequestedVelocity.X, RequestedVelocity.Y,
			Acceleration.X, Acceleration.Y,
			GetMaxSpeed(), MaxWalkSpeed,
			BrakingDecelerationFalling, FallingLateralFriction, BrakingFrictionFactor,
			bUseSeparateBrakingFriction ? 1 : 0, BrakingFriction, AirControl);
	}
}

FString UCCharacterMovementComponent::GetKnockupDiag() const
{
	return FString::Printf(TEXT("brake=%.0f latFric=%.2f fac=%.2f sep=%d brk=%.2f maxWalk=%.0f airCtl=%.2f animRM=%d oRM=%d aRM=%d rm=%d req=%d accel=(%.0f,%.0f)"),
		BrakingDecelerationFalling, FallingLateralFriction, BrakingFrictionFactor,
		bUseSeparateBrakingFriction ? 1 : 0, BrakingFriction, MaxWalkSpeed, AirControl,
		HasAnimRootMotion() ? 1 : 0, CurrentRootMotion.HasOverrideVelocity() ? 1 : 0,
		CurrentRootMotion.HasAdditiveVelocity() ? 1 : 0, CurrentRootMotion.RootMotionSources.Num(),
		bHasRequestedVelocity ? 1 : 0, Acceleration.X, Acceleration.Y);
}

// 击飞滞空期剥离蒙太奇动画根运动（原理见头文件注释）：
// End 段序列的根运动标记让整条蒙太奇成为根运动提供者，滞空段恒等位移替换水平速度造成垂直飞。
// 仅清空本帧提取结果，不动蒙太奇播放——落地 SetBeingLaunched(false) 后 End 段地面根运动照常生效
void UCCharacterMovementComponent::TickCharacterPose(float DeltaTime)
{
	Super::TickCharacterPose(DeltaTime);

	if (ACBaseCharacter* BaseChar = Cast<ACBaseCharacter>(GetCharacterOwner()))
	{
		if (BaseChar->IsBeingLaunched())
		{
			RootMotionParams.Clear();
			AnimRootMotionVelocity = FVector::ZeroVector;
		}
	}
}
