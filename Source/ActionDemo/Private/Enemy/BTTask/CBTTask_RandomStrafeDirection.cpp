// make by linshao

#include "Enemy/BTTask/CBTTask_RandomStrafeDirection.h"

#include "BehaviorTree/BlackboardComponent.h"

UCBTTask_RandomStrafeDirection::UCBTTask_RandomStrafeDirection()
{
	NodeName = TEXT("Random Strafe Direction");

	// 输出键限定 Bool：编辑器下拉只列 Bool 键，防选错类型静默失效
	StrafeLeftKey.AddBoolFilter(this, GET_MEMBER_NAME_CHECKED(UCBTTask_RandomStrafeDirection, StrafeLeftKey));
}

EBTNodeResult::Type UCBTTask_RandomStrafeDirection::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	if (!Blackboard)
	{
		return EBTNodeResult::Failed;
	}

	Blackboard->SetValueAsBool(StrafeLeftKey.SelectedKeyName, FMath::RandBool());
	return EBTNodeResult::Succeeded;
}
