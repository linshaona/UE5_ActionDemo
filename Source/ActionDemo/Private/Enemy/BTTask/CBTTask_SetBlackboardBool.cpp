// make by linshao

#include "Enemy/BTTask/CBTTask_SetBlackboardBool.h"

#include "BehaviorTree/BlackboardComponent.h"
#include "Enemy/CBTBlackboardKeys.h"

UCBTTask_SetBlackboardBool::UCBTTask_SetBlackboardBool()
{
	NodeName = TEXT("Set Blackboard Bool");

	BoolKey.AddBoolFilter(this, GET_MEMBER_NAME_CHECKED(UCBTTask_SetBlackboardBool, BoolKey));
	BoolKey.SelectedKeyName = CBTBlackboardKeys::IsStandoff;
}

EBTNodeResult::Type UCBTTask_SetBlackboardBool::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	if (!Blackboard)
	{
		return EBTNodeResult::Failed;
	}

	Blackboard->SetValueAsBool(BoolKey.SelectedKeyName, bValue);
	return EBTNodeResult::Succeeded;
}

FString UCBTTask_SetBlackboardBool::GetStaticDescription() const
{
	return FString::Printf(TEXT("%s = %s"), *BoolKey.SelectedKeyName.ToString(), bValue ? TEXT("True") : TEXT("False"));
}
