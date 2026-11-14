// make by linshao

#include "Enemy/BTTask/CBTTask_FindLinearStrafePos.h"

#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Enemy/CBTBlackboardKeys.h"
#include "GameFramework/Pawn.h"
#include "NavigationSystem.h"

UCBTTask_FindLinearStrafePos::UCBTTask_FindLinearStrafePos()
{
	NodeName = TEXT("Find Linear Strafe Pos");

	TargetActorKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UCBTTask_FindLinearStrafePos, TargetActorKey), AActor::StaticClass());
	TargetActorKey.SelectedKeyName = CBTBlackboardKeys::TargetActor;

	MoveToPosKey.AddVectorFilter(this, GET_MEMBER_NAME_CHECKED(UCBTTask_FindLinearStrafePos, MoveToPosKey));
	MoveToPosKey.SelectedKeyName = CBTBlackboardKeys::MoveToPos;
}

EBTNodeResult::Type UCBTTask_FindLinearStrafePos::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	const APawn* ControlledPawn = OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr;
	if (!Blackboard || !ControlledPawn)
	{
		return EBTNodeResult::Failed;
	}

	const AActor* Target = Cast<AActor>(Blackboard->GetValueAsObject(TargetActorKey.SelectedKeyName));
	if (!Target)
	{
		return EBTNodeResult::Failed;
	}

	const FVector BossLoc = ControlledPawn->GetActorLocation();
	const FVector TargetLoc = Target->GetActorLocation();

	// 基准方向 = 目标→自己（2D）；与目标重叠时退化为自身反前向
	FVector ToSelfDir = (BossLoc - TargetLoc).GetSafeNormal2D();
	if (ToSelfDir.IsNearlyZero())
	{
		ToSelfDir = (-ControlledPawn->GetActorForwardVector()).GetSafeNormal2D();
		if (ToSelfDir.IsNearlyZero())
		{
			ToSelfDir = FVector::ForwardVector;
		}
	}

	// 横向单位向量（垂直于目标→自己连线）
	const FVector RightDir = FVector::CrossProduct(FVector::UpVector, ToSelfDir).GetSafeNormal2D();

	const float LowDist = FMath::Max(0.0f, FMath::Min(MinDistance, MaxDistance));
	const float HighDist = FMath::Max(LowDist, FMath::Max(MinDistance, MaxDistance));
	const float StepDistance = FMath::FRandRange(LowDist, HighDist);
	const float RequiredValidDist = FMath::Min(FMath::Max(0.0f, MinValidMoveDistance), StepDistance * 0.5f);

	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(ControlledPawn->GetWorld());

	auto TryComputeCandidate = [&](const float DirectionSign, FVector& OutPos) -> bool
	{
		FVector Candidate = BossLoc + RightDir * (DirectionSign * StepDistance);

		// 若落点超出以 TargetActor 为圆心、MaxRadius 为半径的圆，沿圆心方向钳回圆周内
		if (MaxRadius > 0.0f)
		{
			FVector OffsetFromTarget = Candidate - TargetLoc;
			OffsetFromTarget.Z = 0.0f;
			if (OffsetFromTarget.SizeSquared2D() > FMath::Square(MaxRadius))
			{
				const FVector ClampedXY = TargetLoc + OffsetFromTarget.GetSafeNormal2D() * MaxRadius;
				Candidate.X = ClampedXY.X;
				Candidate.Y = ClampedXY.Y;
			}
		}

		// 投影到 NavMesh，不可达则返回 false 以便尝试反方向
		if (NavSys)
		{
			FNavLocation Projected;
			if (!NavSys->ProjectPointToNavigation(Candidate, Projected, FVector(200.0f, 200.0f, 500.0f)))
			{
				return false;
			}
			Candidate = Projected.Location;
		}

		if (RequiredValidDist > 0.0f && FVector::DistSquared2D(BossLoc, Candidate) < FMath::Square(RequiredValidDist))
		{
			return false;
		}

		OutPos = Candidate;
		return true;
	};

	const float FirstSign = FMath::RandBool() ? 1.0f : -1.0f;
	FVector ChosenPos = FVector::ZeroVector;
	if (!TryComputeCandidate(FirstSign, ChosenPos) && !TryComputeCandidate(-FirstSign, ChosenPos))
	{
		return EBTNodeResult::Failed;
	}

	Blackboard->SetValueAsVector(MoveToPosKey.SelectedKeyName, ChosenPos);
	return EBTNodeResult::Succeeded;
}
