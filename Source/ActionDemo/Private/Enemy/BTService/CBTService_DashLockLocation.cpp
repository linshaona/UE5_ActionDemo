// make by linshao

#include "Enemy/BTService/CBTService_DashLockLocation.h"

#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"

UCBTService_DashLockLocation::UCBTService_DashLockLocation()
{
	NodeName = TEXT("Dash Lock Location");
	bNotifyBecomeRelevant = true;
	bNotifyCeaseRelevant = true;
	bNotifyTick = false;
	bNotifyOnSearch = false;
}

void UCBTService_DashLockLocation::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Super::OnBecomeRelevant(OwnerComp, NodeMemory);

	UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	if (!Blackboard || LockLocationKeyName == NAME_None)
	{
		return;
	}

	// 键已有值（非零向量）= 同一决策窗口的再次进入，保持既有锁点不重新快照
	FVector CurrentLockLocation;
	const FBlackboard::FKey LockKey = Blackboard->GetKeyID(LockLocationKeyName);
	if (Blackboard->GetLocationFromEntry(LockKey, CurrentLockLocation) && !CurrentLockLocation.IsZero())
	{
		return;
	}

	// 首次进分支（或上次退出已清键）：快照当前目标位置
	const AActor* Target = Cast<AActor>(Blackboard->GetValueAsObject(SourceActorKeyName));
	if (!Target)
	{
		return;
	}
	Blackboard->SetValueAsVector(LockLocationKeyName, Target->GetActorLocation());
}

void UCBTService_DashLockLocation::OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	if (Blackboard && LockLocationKeyName != NAME_None)
	{
		// 分支退出即锁点失效；零向量=无锁约定（GA 读键时回退最近玩家解析）
		Blackboard->SetValueAsVector(LockLocationKeyName, FVector::ZeroVector);
	}

	Super::OnCeaseRelevant(OwnerComp, NodeMemory);
}
