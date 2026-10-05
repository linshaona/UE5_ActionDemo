// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "CBTService_RandomLocation.generated.h"

/**
 * 随机巡逻点服务：分支激活时取一个巡逻落点写入 LocationKey（Vector 类型）。
 * 落点来源由 Controller 决定——指认了 PatrolZone 则在区域内采样，否则以出生点
 * （HomeLocation）为圆心的可达随机点兜底；移动由树上绑同一键的 BTTask_MoveTo 执行
 * （服务只写点，不做移动）。
 *
 * tick 兜底重选：每 Interval 检查一次，落点键为空或受控 Pawn 已到达（距当前落点
 * <= ArrivalThreshold）时换新点——巡逻分支无论"外层重激活"还是"分支内自循环"都可持续换向
 */
UCLASS()
class ACTIONDEMO_API UCBTService_RandomLocation : public UBTService
{
	GENERATED_BODY()

public:
	UCBTService_RandomLocation();

protected:
	virtual void OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

	/** 取一个巡逻落点并写入 LocationKey（取不到时保留旧值并打警告） */
	void PickAndWriteLocation(UBehaviorTreeComponent& OwnerComp);

	/** 随机落点写入的黑板键（Vector；树上 MoveTo 绑定同一键） */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector LocationKey;

	/** 兜底圆形随机的半径（Controller 未指认 PatrolZone 时生效） */
	UPROPERTY(EditAnywhere, Category = "Blackboard", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float SearchRadius = 1000.0f;

	/** 到达判定：Pawn 与当前落点距离小于该值即视为到达，换新落点 */
	UPROPERTY(EditAnywhere, Category = "Blackboard", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float ArrivalThreshold = 150.0f;
};
