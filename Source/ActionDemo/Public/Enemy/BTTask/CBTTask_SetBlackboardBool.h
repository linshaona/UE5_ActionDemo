// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "CBTTask_SetBlackboardBool.generated.h"

/**
 * 设置黑板 Bool 键任务（即时完成）：写入指定 Bool 键值后直接返回 Succeeded，
 * 用于对峙状态切换（如进入/退出 IsStandoff）。
 */
UCLASS()
class ACTIONDEMO_API UCBTTask_SetBlackboardBool : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UCBTTask_SetBlackboardBool();

	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual FString GetStaticDescription() const override;

protected:
	/** 要写入的黑板 Bool 键 */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector BoolKey;

	/** 写入的目标布尔值 */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	bool bValue = true;
};
