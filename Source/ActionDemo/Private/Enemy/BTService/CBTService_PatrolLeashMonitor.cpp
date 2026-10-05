// make by linshao

#include "Enemy/BTService/CBTService_PatrolLeashMonitor.h"

#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Enemy/CBaseEnemyController.h"

UCBTService_PatrolLeashMonitor::UCBTService_PatrolLeashMonitor()
{
	NodeName = TEXT("Patrol Leash Monitor");

	// 常驻监听：0.5s 一查，激活即先刷一次
	bNotifyBecomeRelevant = true;
	bNotifyTick = true;
	Interval = 0.5f;

	OutOfRangeKey.AddBoolFilter(this, GET_MEMBER_NAME_CHECKED(UCBTService_PatrolLeashMonitor, OutOfRangeKey));
	AnchorKey.AddVectorFilter(this, GET_MEMBER_NAME_CHECKED(UCBTService_PatrolLeashMonitor, AnchorKey));
}

void UCBTService_PatrolLeashMonitor::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Super::OnBecomeRelevant(OwnerComp, NodeMemory);
	RefreshBlackboard(OwnerComp);
}

void UCBTService_PatrolLeashMonitor::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);
	RefreshBlackboard(OwnerComp);
}

void UCBTService_PatrolLeashMonitor::RefreshBlackboard(UBehaviorTreeComponent& OwnerComp)
{
	UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	ACBaseEnemyController* EnemyController = Cast<ACBaseEnemyController>(OwnerComp.GetAIOwner());
	if (!Blackboard || !EnemyController)
	{
		return;
	}

	Blackboard->SetValueAsBool(OutOfRangeKey.SelectedKeyName, EnemyController->GetPatrolOvershootDistance() > LeashDistance);
	Blackboard->SetValueAsVector(AnchorKey.SelectedKeyName, EnemyController->GetPatrolAnchor());
}
