// make by linshao

#include "Enemy/BTService/CBTService_StandoffExit.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Character/CBaseCharacter.h"
#include "Enemy/CBTBlackboardKeys.h"
#include "Engine/World.h"

namespace
{
struct FBTStandoffExitMemory
{
	double EndWorldTime = 0.0;
	bool bHasActiveDeadline = false;
	bool bExitedByCondition = false;
};
}

UCBTService_StandoffExit::UCBTService_StandoffExit()
{
	NodeName = TEXT("Standoff Exit");

	// 每帧实时检测距离与超时，不依赖黑板 0.5s 更新频率
	bNotifyBecomeRelevant = true;
	bNotifyCeaseRelevant = false;
	bNotifyTick = true;
	Interval = 0.0f;
	RandomDeviation = 0.0f;

	TargetActorKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UCBTService_StandoffExit, TargetActorKey), AActor::StaticClass());
	TargetActorKey.SelectedKeyName = CBTBlackboardKeys::TargetActor;

	IsStandoffKey.AddBoolFilter(this, GET_MEMBER_NAME_CHECKED(UCBTService_StandoffExit, IsStandoffKey));
	IsStandoffKey.SelectedKeyName = CBTBlackboardKeys::IsStandoff;
}

FString UCBTService_StandoffExit::GetStaticDescription() const
{
	return FString::Printf(TEXT("%s: %.1fs / <= %.0fcm -> %s = false"),
		*Super::GetStaticDescription(), Duration, ExitRadius, *IsStandoffKey.SelectedKeyName.ToString());
}

uint16 UCBTService_StandoffExit::GetInstanceMemorySize() const
{
	return sizeof(FBTStandoffExitMemory);
}

void UCBTService_StandoffExit::InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory,
	EBTMemoryInit::Type InitType) const
{
	InitializeNodeMemory<FBTStandoffExitMemory>(NodeMemory, InitType);
}

void UCBTService_StandoffExit::CleanupMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory,
	EBTMemoryClear::Type CleanupType) const
{
	CleanupNodeMemory<FBTStandoffExitMemory>(NodeMemory, CleanupType);
}

void UCBTService_StandoffExit::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Super::OnBecomeRelevant(OwnerComp, NodeMemory);

	FBTStandoffExitMemory* Memory = CastInstanceNodeMemory<FBTStandoffExitMemory>(NodeMemory);
	const UWorld* World = OwnerComp.GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;

	// 仅首次进入或上一轮已通过退出条件结束对峙时重开计时；
	// 中途被 >800 追击等暂时打断后返回（未通过退出条件退出）沿用原截止时间，防无限续杯
	if (!Memory->bHasActiveDeadline || Memory->bExitedByCondition)
	{
		if (Duration > 0.0f)
		{
			Memory->EndWorldTime = Now + static_cast<double>(Duration);
			Memory->bHasActiveDeadline = true;
		}
		else
		{
			Memory->EndWorldTime = 0.0;
			Memory->bHasActiveDeadline = false;
		}
	}
	Memory->bExitedByCondition = false;
}

void UCBTService_StandoffExit::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

	UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	if (!Blackboard)
	{
		return;
	}

	FBTStandoffExitMemory* Memory = CastInstanceNodeMemory<FBTStandoffExitMemory>(NodeMemory);
	if (Memory->bExitedByCondition)
	{
		return;
	}

	const AAIController* Controller = OwnerComp.GetAIOwner();
	const APawn* Boss = Controller ? Controller->GetPawn() : nullptr;
	const AActor* Target = Cast<AActor>(Blackboard->GetValueAsObject(TargetActorKey.SelectedKeyName));

	bool bShouldExit = false;

	if (!IsValid(Boss) || !IsValid(Target) || Target == Boss)
	{
		bShouldExit = true;
	}
	else if (const ACBaseCharacter* Character = Cast<ACBaseCharacter>(Target); Character && !Character->GetAlive())
	{
		bShouldExit = true;
	}
	else
	{
		if (Duration > 0.0f && Memory->bHasActiveDeadline)
		{
			const UWorld* World = OwnerComp.GetWorld();
			if (World && World->GetTimeSeconds() >= Memory->EndWorldTime)
			{
				bShouldExit = true;
			}
		}

		if (!bShouldExit && ExitRadius > 0.0f)
		{
			const double DistanceSquared = FVector::DistSquared2D(Boss->GetActorLocation(), Target->GetActorLocation());
			if (DistanceSquared <= FMath::Square(static_cast<double>(ExitRadius)))
			{
				bShouldExit = true;
			}
		}
	}

	if (bShouldExit)
	{
		Memory->bExitedByCondition = true;
		Memory->bHasActiveDeadline = false;
		Blackboard->SetValueAsBool(IsStandoffKey.SelectedKeyName, false);
	}
}

void UCBTService_StandoffExit::OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Super::OnCeaseRelevant(OwnerComp, NodeMemory);
}
