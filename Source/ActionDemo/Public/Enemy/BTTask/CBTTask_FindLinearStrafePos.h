// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "CBTTask_FindLinearStrafePos.generated.h"

/**
 * 直线横移落点任务（即时）：随机选取左/右方向与 [MinDistance, MaxDistance] 步长，
 * 计算垂直于“目标→自己”连线的直线横移点；若超出以目标为圆心、MaxRadius 为半径的圆，
 * 则沿圆心方向钳回圆周内，投影 NavMesh 后写入 MoveToPos。
 *
 * 首选方向不可达或贴墙位移过短时自动尝试反方向；两侧均不可行时返回 Failed。
 */
UCLASS()
class ACTIONDEMO_API UCBTTask_FindLinearStrafePos : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UCBTTask_FindLinearStrafePos();

	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

protected:
	/** 目标 Actor 读入的黑板键（Object：作为限定圆圆心与横移基准方向） */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector TargetActorKey;

	/** 落点写出的黑板键（Vector：输出计算后的直线横移目标点） */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector MoveToPosKey;

	/** 以 TargetActor 为圆心的限定圆最大半径（cm；<= 0 时不限制半径） */
	UPROPERTY(EditAnywhere, Category = "Strafe", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float MaxRadius = 1000.0f;

	/** 单次横移最小步长（cm） */
	UPROPERTY(EditAnywhere, Category = "Strafe", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float MinDistance = 100.0f;

	/** 单次横移最大步长（cm） */
	UPROPERTY(EditAnywhere, Category = "Strafe", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float MaxDistance = 300.0f;

	/** 投影后有效水平位移低于该值视为贴墙，自动改试反方向（cm） */
	UPROPERTY(EditAnywhere, Category = "Strafe", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float MinValidMoveDistance = 50.0f;
};
