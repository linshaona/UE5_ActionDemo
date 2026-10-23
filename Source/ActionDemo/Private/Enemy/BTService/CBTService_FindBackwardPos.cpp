// make by linshao

#include "Enemy/BTService/CBTService_FindBackwardPos.h"

#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "GameFramework/Pawn.h"
#include "NavigationSystem.h"

UCBTService_FindBackwardPos::UCBTService_FindBackwardPos()
{
	NodeName = TEXT("Find Backward Pos");

	// 激活即算首个落点（MoveTo 执行前必有点可绑）+ tick 持续刷新（Interval 走 UBTService 默认 0.5s）
	bNotifyBecomeRelevant = true;
	bNotifyTick = true;

	// 键限定类型：编辑器下拉只列对应类型键，防选错类型静默失效
	TargetActorKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UCBTService_FindBackwardPos, TargetActorKey), AActor::StaticClass());
	MoveToPosKey.AddVectorFilter(this, GET_MEMBER_NAME_CHECKED(UCBTService_FindBackwardPos, MoveToPosKey));
}

void UCBTService_FindBackwardPos::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Super::OnBecomeRelevant(OwnerComp, NodeMemory);
	RefreshBackwardPos(OwnerComp);
}

void UCBTService_FindBackwardPos::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);
	RefreshBackwardPos(OwnerComp);
}

void UCBTService_FindBackwardPos::RefreshBackwardPos(UBehaviorTreeComponent& OwnerComp)
{
	UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	const APawn* ControlledPawn = OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr;
	if (!Blackboard || !ControlledPawn)
	{
		return;
	}

	AActor* Target = Cast<AActor>(Blackboard->GetValueAsObject(TargetActorKey.SelectedKeyName));
	if (!Target)
	{
		return; // 无目标：保留旧落点（外层距离装饰器/目标更新服务会停掉本分支）
	}

	// 远离方向 = "目标→自己"的 2D 单位向量；与目标水平重叠时退化为自身朝向
	FVector AwayDir = (ControlledPawn->GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();
	if (AwayDir.IsNearlyZero())
	{
		AwayDir = ControlledPawn->GetActorForwardVector().GetSafeNormal2D();
	}

	FVector RetreatPos = ControlledPawn->GetActorLocation() + AwayDir * RetreatDistance;

	// 投影 navmesh：后撤点可能推出场地边界/落进不可达处，投影拉回最近可达点
	// （与 CPatrolZone 采样同惯例；投影失败保留原始落点交给 MoveTo 自行失败结束分支）
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(ControlledPawn->GetWorld());
	if (NavSys)
	{
		FNavLocation Projected;
		if (NavSys->ProjectPointToNavigation(RetreatPos, Projected, FVector(200.0f, 200.0f, 500.0f)))
		{
			RetreatPos = Projected.Location;
		}
	}

	Blackboard->SetValueAsVector(MoveToPosKey.SelectedKeyName, RetreatPos);
}
