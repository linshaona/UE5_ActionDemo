// make by linshao

#include "Enemy/BTTask/CBTTask_WaitForStandoffExit.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Character/CBaseCharacter.h"
#include "Enemy/CBTBlackboardKeys.h"

UCBTTask_WaitForStandoffExit::UCBTTask_WaitForStandoffExit()
{
	NodeName = TEXT("Wait For Standoff Exit");
	bNotifyTick = true;
	bTickIntervals = true;

	BlackboardKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UCBTTask_WaitForStandoffExit, BlackboardKey), AActor::StaticClass());
	BlackboardKey.SelectedKeyName = CBTBlackboardKeys::TargetActor;
}

uint16 UCBTTask_WaitForStandoffExit::GetInstanceMemorySize() const
{
	return sizeof(float);
}

EBTNodeResult::Type UCBTTask_WaitForStandoffExit::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	float& RemainingTime = *CastInstanceNodeMemory<float>(NodeMemory);
	RemainingTime = FMath::Max(0.0f, Duration);

	// 每帧检查距离，使用引擎的间隔计时补偿以排除任务激活前累计的 DeltaTime。
	SetNextTickTime(NodeMemory, 0.0f);
	return CheckExit(OwnerComp, RemainingTime);
}

void UCBTTask_WaitForStandoffExit::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	float& RemainingTime = *CastInstanceNodeMemory<float>(NodeMemory);
	RemainingTime -= DeltaSeconds;

	const EBTNodeResult::Type Result = CheckExit(OwnerComp, RemainingTime);
	if (Result != EBTNodeResult::InProgress)
	{
		FinishLatentTask(OwnerComp, Result);
	}
}

EBTNodeResult::Type UCBTTask_WaitForStandoffExit::CheckExit(const UBehaviorTreeComponent& OwnerComp, float RemainingTime) const
{
	const AAIController* Controller = OwnerComp.GetAIOwner();
	const APawn* Boss = Controller ? Controller->GetPawn() : nullptr;
	const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	const AActor* Target = Blackboard ? Cast<AActor>(Blackboard->GetValueAsObject(GetSelectedBlackboardKey())) : nullptr;
	if (!IsValid(Boss) || !IsValid(Target) || Target == Boss)
	{
		return EBTNodeResult::Failed;
	}

	// 黑板由目标服务定期更新，当前目标死亡时无需等它刷新再退出任务。
	if (const ACBaseCharacter* Character = Cast<ACBaseCharacter>(Target); Character && !Character->GetAlive())
	{
		return EBTNodeResult::Failed;
	}

	const double Radius = FMath::Max(0.0f, ExitRadius);
	const double DistanceSquared = FVector::DistSquared2D(Boss->GetActorLocation(), Target->GetActorLocation());
	return RemainingTime <= 0.0f || DistanceSquared <= FMath::Square(Radius)
		? EBTNodeResult::Succeeded
		: EBTNodeResult::InProgress;
}
