// make by linshao

#include "Enemy/BTService/CBTService_LockedTarget.h"

#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/Tasks/BTTask_RotateToFaceBBEntry.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"

namespace
{
	constexpr float MinStepTurnAngle = 30.0f;
	constexpr float TurnStepDistance = 65.0f;
	constexpr float TurnStepInputScale = 0.45f;
}

UCBTService_LockedTarget::UCBTService_LockedTarget()
{
	NodeName = TEXT("Locked Target");

	// 锁定面向必须逐帧插值：Interval=0（+RandomDeviation=0）时 ScheduleNextTick 恒 ≤0，
	// 引擎每帧重入 WrappedTickNode（引擎语义实测：bTickIntervals=true 下剩余时间 ≤0 即 tick）
	bNotifyBecomeRelevant = true;
	bNotifyCeaseRelevant = true;
	bNotifyTick = true;
	Interval = 0.0f;
	RandomDeviation = 0.0f;

	// 键限定类型：编辑器下拉只列对应类型键，防选错类型静默失效
	TargetActorKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UCBTService_LockedTarget, TargetActorKey), AActor::StaticClass());
}

uint16 UCBTService_LockedTarget::GetInstanceMemorySize() const
{
	return sizeof(FBTLockedTargetMemory);
}

bool UCBTService_LockedTarget::IsTurnTaskControllingFacing(const UBehaviorTreeComponent& OwnerComp)
{
	const auto* Task = Cast<UBTTask_RotateToFaceBBEntry>(OwnerComp.GetActiveNode());
	return Task && Task->Services.ContainsByPredicate([](const UBTService* Service)
	{
		const auto* LockedTarget = Cast<UCBTService_LockedTarget>(Service);
		return LockedTarget && !LockedTarget->bOnlyRotateWhenMoving;
	});
}

void UCBTService_LockedTarget::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Super::OnBecomeRelevant(OwnerComp, NodeMemory);

	FBTLockedTargetMemory* Memory = CastInstanceNodeMemory<FBTLockedTargetMemory>(NodeMemory);
	Memory->bSavedRotationMode = false;
	Memory->bSavedOrientToMovement = false;
	Memory->bSavedUseControllerDesiredRotation = false;
	Memory->bTurnTaskControlsFacing = false;
	Memory->bCanStepDuringTurn = false;
	Memory->TurnStepSide = 0.0f;

	ACharacter* ControlledCharacter = OwnerComp.GetAIOwner() ? Cast<ACharacter>(OwnerComp.GetAIOwner()->GetPawn()) : nullptr;
	UCharacterMovementComponent* MoveComp = ControlledCharacter ? ControlledCharacter->GetCharacterMovement() : nullptr;
	if (MoveComp)
	{
		// 接管旋转模式：移动不再带旋转（横移切线方向），朝向由 TickNode 转向目标
		// （Actor yaw + ControlRotation 双写，bUseControllerDesiredRotation 让 CMC 吃后者）
		Memory->bSavedRotationMode = true;
		Memory->bSavedOrientToMovement = MoveComp->bOrientRotationToMovement;
		Memory->bSavedUseControllerDesiredRotation = MoveComp->bUseControllerDesiredRotation;
		MoveComp->bOrientRotationToMovement = false;
		const UBTNode* OwnerNode = GetMyNode();
		Memory->bTurnTaskControlsFacing = !bOnlyRotateWhenMoving && OwnerNode && OwnerNode->IsA<UBTTask_RotateToFaceBBEntry>();
		const bool bAllowRotate = !bOnlyRotateWhenMoving || (ControlledCharacter->GetVelocity().Size2D() >= 10.0f);
		// Focus can set Controller yaw directly to the target. Let only this service
		// turn the body while the pre-attack task is active.
		MoveComp->bUseControllerDesiredRotation = bAllowRotate && !Memory->bTurnTaskControlsFacing;

		Memory->bCanStepDuringTurn = Memory->bTurnTaskControlsFacing
			&& ControlledCharacter->GetVelocity().SizeSquared2D() < FMath::Square(10.0f);
		Memory->TurnStartLocation = FVector2f(FVector2D(ControlledCharacter->GetActorLocation()));
	}
}

void UCBTService_LockedTarget::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);
	if (GetMyNode() != OwnerComp.GetActiveNode() && IsTurnTaskControllingFacing(OwnerComp))
	{
		return;
	}
	LockedFaceTarget(OwnerComp, *CastInstanceNodeMemory<FBTLockedTargetMemory>(NodeMemory), DeltaSeconds);
}

void UCBTService_LockedTarget::OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	FBTLockedTargetMemory* Memory = CastInstanceNodeMemory<FBTLockedTargetMemory>(NodeMemory);
	if (Memory->bSavedRotationMode)
	{
		ACharacter* ControlledCharacter = OwnerComp.GetAIOwner() ? Cast<ACharacter>(OwnerComp.GetAIOwner()->GetPawn()) : nullptr;
		UCharacterMovementComponent* MoveComp = ControlledCharacter ? ControlledCharacter->GetCharacterMovement() : nullptr;
		if (MoveComp)
		{
			if (Memory->TurnStepSide != 0.0f)
			{
				// Finish the step before handing back control to the attack or next branch.
				MoveComp->ConsumeInputVector();
				if (MoveComp->IsMovingOnGround() && !MoveComp->HasAnimRootMotion())
				{
					MoveComp->StopMovementImmediately();
				}
			}
			// 恢复进入前配置：其余分支回到"朝向跟随移动方向"的历史行为
			MoveComp->bOrientRotationToMovement = Memory->bSavedOrientToMovement;
			MoveComp->bUseControllerDesiredRotation = Memory->bSavedUseControllerDesiredRotation;
		}
		Memory->bSavedRotationMode = false;
	}
	Super::OnCeaseRelevant(OwnerComp, NodeMemory);
}

void UCBTService_LockedTarget::LockedFaceTarget(UBehaviorTreeComponent& OwnerComp, FBTLockedTargetMemory& Memory,
	float DeltaSeconds)
{
	const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	APawn* ControlledPawn = OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr;
	if (!Blackboard || !ControlledPawn)
	{
		return;
	}

	const ACharacter* ControlledCharacter = Cast<ACharacter>(ControlledPawn);
	UCharacterMovementComponent* MoveComp = ControlledCharacter ? ControlledCharacter->GetCharacterMovement() : nullptr;

	if (bOnlyRotateWhenMoving && ControlledPawn->GetVelocity().Size2D() < 10.0f)
	{
		if (MoveComp)
		{
			MoveComp->bUseControllerDesiredRotation = false;
		}
		return;
	}

	if (MoveComp)
	{
		MoveComp->bUseControllerDesiredRotation = !Memory.bTurnTaskControlsFacing;
	}

	const AActor* Target = Cast<AActor>(Blackboard->GetValueAsObject(TargetActorKey.SelectedKeyName));
	if (!Target)
	{
		return; // 无目标：保持当前朝向（外层距离装饰器/目标更新服务会停掉本分支）
	}

	// 目标方向 2D；与目标水平重叠时无从转向，保持当前朝向
	const FVector ToTarget = Target->GetActorLocation() - ControlledPawn->GetActorLocation();
	const FVector ToTarget2D = ToTarget.GetSafeNormal2D();
	if (ToTarget2D.IsNearlyZero())
	{
		return;
	}

	// 恒定角速度逼近目标 yaw：帧率无关；RInterpConstantTo 处理 yaw ±180° 环绕
	// （FInterpConstantTo 线性插值会绕远路），目标 pitch/roll 取当前值即只转 yaw 平面
	const FRotator CurrentRot = ControlledPawn->GetActorRotation();
	const float TargetYaw = ToTarget2D.Rotation().Yaw;
	if (Memory.bCanStepDuringTurn && MoveComp && MoveComp->IsMovingOnGround() && !MoveComp->HasAnimRootMotion())
	{
		const double TurnAngle = FMath::FindDeltaAngleDegrees(CurrentRot.Yaw, static_cast<double>(TargetYaw));
		const FVector2f CurrentLocation(FVector2D(ControlledPawn->GetActorLocation()));
		const float StepDistance = FVector2f::Distance(Memory.TurnStartLocation, CurrentLocation);
		if (StepDistance < TurnStepDistance && (Memory.TurnStepSide != 0.0f || FMath::Abs(TurnAngle) >= MinStepTurnAngle))
		{
			if (Memory.TurnStepSide == 0.0f)
			{
				Memory.TurnStepSide = TurnAngle > 0.0 ? 1.0f : -1.0f;
			}
			// A short lateral step drives the regular locomotion pose. Move tangentially
			// so that a point-blank target doesn't block the step by standing in front of it.
			const FVector Side = FVector::CrossProduct(FVector::UpVector, ToTarget2D) * Memory.TurnStepSide;
			const float InputScale = TurnStepInputScale * FMath::Clamp((TurnStepDistance - StepDistance) / 20.0f, 0.0f, 1.0f);
			ControlledPawn->AddMovementInput(Side, InputScale);
		}
	}
	const FRotator NewRot = FMath::RInterpConstantTo(
		CurrentRot, FRotator(CurrentRot.Pitch, TargetYaw, CurrentRot.Roll), DeltaSeconds, FaceTurnRate);
	ControlledPawn->SetActorRotation(NewRot);

	// 同步 ControlRotation：bUseControllerDesiredRotation=true 时 CMC 每次移动更新
	// 都把胶囊拧向控制器 yaw，不同步的话朝向会退回进入时的角度
	if (bSyncControlRotation)
	{
		if (AAIController* AIController = OwnerComp.GetAIOwner())
		{
			AIController->SetControlRotation(NewRot);
		}
	}
}
