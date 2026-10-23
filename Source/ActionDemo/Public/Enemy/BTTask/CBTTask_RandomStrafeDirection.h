// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "CBTTask_RandomStrafeDirection.generated.h"

/**
 * 横移方向任务（即时）：随机决定本轮横移朝向（左/右）写入 Bool 键，
 * 供 UCBTService_FindStrafePos 读方向算圆弧落点。
 *
 * 挂在横移 Sequence 开头：每轮"MoveTo 到点 + Wait"结束、序列回卷时重新执行——
 * 换句话说每绕一段就随机换一次边，形成不规则的环绕走位（防玩家读节奏）。
 * 只写方向不写位置：落点由 FindStrafePos 在分支激活瞬间（OnBecomeRelevant）立即补上。
 */
UCLASS()
class ACTIONDEMO_API UCBTTask_RandomStrafeDirection : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UCBTTask_RandomStrafeDirection();

	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

protected:
	/** 横移方向写入的黑板键（Bool：true=左 / false=右；FindStrafePos 读同一键） */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector StrafeLeftKey;
};
