// make by linshao

#include "Enemy/BTService/CBTService_FindStrafePos.h"

#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "GameFramework/Pawn.h"
#include "NavigationSystem.h"

UCBTService_FindStrafePos::UCBTService_FindStrafePos()
{
	NodeName = TEXT("Find Strafe Pos");

	// 激活即算首个落点（MoveTo 执行前必有点可绑）+ tick 持续刷新（Interval 走 UBTService 默认 0.5s）
	bNotifyBecomeRelevant = true;
	bNotifyTick = true;

	// 键限定类型：编辑器下拉只列对应类型键，防选错类型静默失效
	TargetActorKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UCBTService_FindStrafePos, TargetActorKey), AActor::StaticClass());
	StrafeLeftKey.AddBoolFilter(this, GET_MEMBER_NAME_CHECKED(UCBTService_FindStrafePos, StrafeLeftKey));
	MoveToPosKey.AddVectorFilter(this, GET_MEMBER_NAME_CHECKED(UCBTService_FindStrafePos, MoveToPosKey));
}

void UCBTService_FindStrafePos::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Super::OnBecomeRelevant(OwnerComp, NodeMemory);
	RefreshStrafePos(OwnerComp);
}

void UCBTService_FindStrafePos::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);
	RefreshStrafePos(OwnerComp);
}

void UCBTService_FindStrafePos::RefreshStrafePos(UBehaviorTreeComponent& OwnerComp)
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

	// 基准方向 = "目标→自己"（2D）；与目标水平重叠时退化为自身朝向，保证总有有效方向
	FVector ToSelf = ControlledPawn->GetActorLocation() - Target->GetActorLocation();
	ToSelf.Z = 0.0f;
	FVector BaseDir = ToSelf.GetSafeNormal2D();
	if (BaseDir.IsNearlyZero())
	{
		BaseDir = ControlledPawn->GetActorForwardVector().GetSafeNormal2D();
	}

	// 半径 = 当前敌我 2D 距离（等距环绕的"等距"来源；重叠时钳到下限防原地小圈）
	const float Radius = FMath::Max(ToSelf.Size2D(), MinStrafeRadius);

	// 绕 Z 轴旋转：StrafeLeft=true 逆时针（俯视）/ false 顺时针，转 StrafeAngleDeg 得弧上落点方向
	const FVector ArcDir = BaseDir.RotateAngleAxis(
		StrafeAngleDeg * (Blackboard->GetValueAsBool(StrafeLeftKey.SelectedKeyName) ? 1.0f : -1.0f),
		FVector::UpVector);
	FVector StrafePos = Target->GetActorLocation() + ArcDir * Radius;

	// 投影 navmesh：圆弧点可能落进不可达处（台阶/边界外），投影拉回最近可达点
	// （与 CPatrolZone 采样同惯例；投影失败保留原始落点交给 MoveTo 自行失败换向）
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(ControlledPawn->GetWorld());
	if (NavSys)
	{
		FNavLocation Projected;
		if (NavSys->ProjectPointToNavigation(StrafePos, Projected, FVector(200.0f, 200.0f, 500.0f)))
		{
			StrafePos = Projected.Location;
		}
	}

	Blackboard->SetValueAsVector(MoveToPosKey.SelectedKeyName, StrafePos);
}
