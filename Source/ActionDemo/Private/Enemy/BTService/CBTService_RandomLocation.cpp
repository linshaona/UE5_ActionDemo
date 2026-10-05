// make by linshao

#include "Enemy/BTService/CBTService_RandomLocation.h"

#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Enemy/CBaseEnemyController.h"
#include "NavigationSystem.h"

UCBTService_RandomLocation::UCBTService_RandomLocation()
{
	NodeName = TEXT("Random Location");

	// 激活拾取 + tick 到达重选（Interval 走 UBTService 默认 0.5s）
	bNotifyBecomeRelevant = true;
	bNotifyTick = true;

	// 输出键限定 Vector：编辑器下拉只列 Vector 键，防选错类型静默失效
	LocationKey.AddVectorFilter(this, GET_MEMBER_NAME_CHECKED(UCBTService_RandomLocation, LocationKey));
}

void UCBTService_RandomLocation::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Super::OnBecomeRelevant(OwnerComp, NodeMemory);
	PickAndWriteLocation(OwnerComp);
}

void UCBTService_RandomLocation::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

	UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	const APawn* ControlledPawn = OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr;
	if (!Blackboard || !ControlledPawn)
	{
		return;
	}

	// 键为空（合法 navmesh 落点几乎不可能恰为零值）或已到达：换新落点
	const FVector CurrentTarget = Blackboard->GetValueAsVector(LocationKey.SelectedKeyName);
	if (CurrentTarget.IsZero() || FVector::Dist(ControlledPawn->GetActorLocation(), CurrentTarget) <= ArrivalThreshold)
	{
		PickAndWriteLocation(OwnerComp);
	}
}

void UCBTService_RandomLocation::PickAndWriteLocation(UBehaviorTreeComponent& OwnerComp)
{
	UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	ACBaseEnemyController* EnemyController = Cast<ACBaseEnemyController>(OwnerComp.GetAIOwner());
	if (!Blackboard || !EnemyController)
	{
		return;
	}

	FNavLocation RandomPoint;
	if (EnemyController->GetRandomPatrolPoint(SearchRadius, RandomPoint))
	{
		Blackboard->SetValueAsVector(LocationKey.SelectedKeyName, RandomPoint.Location);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[BTService] %s 未取到巡逻随机点（无导航系统/区域内无 navmesh），保留原 Location"),
			*GetNameSafe(EnemyController->GetPawn()));
	}
}
