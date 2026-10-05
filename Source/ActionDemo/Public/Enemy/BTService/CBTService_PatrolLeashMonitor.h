// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "CBTService_PatrolLeashMonitor.generated.h"

/**
 * 巡逻 leash 监听服务（建议挂 Root 全局常驻）：定期把"是否越界"与"巡逻锚点"写入黑板，
 * 供树上分流——[OutOfRange == true] 回家分支（abort 低优先级），[== false] 追击/巡逻分支。
 * 追击为软约束（可出圈），越界即由回家分支拉回，回到锚的 leash 范围内后自动恢复巡逻。
 *
 * 两个键由本服务独占写入（根级单写者，无残留状态）；越界阈值 LeashDistance 在节点上配，
 * 越界距离的度量（区域包围盒/出生点）由 Controller::GetPatrolOvershootDistance 决定
 */
UCLASS()
class ACTIONDEMO_API UCBTService_PatrolLeashMonitor : public UBTService
{
	GENERATED_BODY()

public:
	UCBTService_PatrolLeashMonitor();

protected:
	virtual void OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

	/** 刷新越界标记与巡逻锚点两个黑板键 */
	void RefreshBlackboard(UBehaviorTreeComponent& OwnerComp);

	/** 越界标记键（Bool） */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector OutOfRangeKey;

	/** 巡逻锚点键（Vector；回家分支 MoveTo 绑定） */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector AnchorKey;

	/** leash 距离：与巡逻锚的越界距离超过该值即写 OutOfRange = true */
	UPROPERTY(EditAnywhere, Category = "Patrol", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float LeashDistance = 500.0f;
};
