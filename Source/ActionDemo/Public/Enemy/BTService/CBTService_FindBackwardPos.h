// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "CBTService_FindBackwardPos.generated.h"

/**
 * 后撤落点服务：沿"目标→自己"的 2D 远离方向推进 RetreatDistance 得到后撤点，
 * 投影 navmesh 后写入 MoveToPos 键（对应截图 BTS_FindBackwardPos）。
 *
 * 每 Interval 以"当前自身位置"为基点重算——分支持续激活期间落点不断前移，
 * AI 是持续拉开距离（直到距离越过后撤退出阈值、树上 aborts self 装饰器结束分支），
 * 而不是"退到一个固定点停下"。树上 MoveTo 绑同一键并勾 Observe Blackboard Value
 * 吃每次刷新。贴墙后投影会把落点拉回最近可达点，AI 退到墙边即到点，自然停住。
 */
UCLASS()
class ACTIONDEMO_API UCBTService_FindBackwardPos : public UBTService
{
	GENERATED_BODY()

public:
	UCBTService_FindBackwardPos();

protected:
	virtual void OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

	/** 计算后撤落点并写入 MoveToPos 键（无目标/无受控 Pawn 时保留旧值） */
	void RefreshBackwardPos(UBehaviorTreeComponent& OwnerComp);

	/** 目标 Actor 读入的黑板键（Object；与 UpdateTargetInfo 的 TargetActorKey 指同一键） */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector TargetActorKey;

	/** 落点写出的黑板键（Vector；树上 MoveTo 绑定同一键，须勾 Observe Blackboard Value） */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector MoveToPosKey;

	/** 每次 Interval 落点向远离目标方向推进的距离（cm；配合 0.5s 间隔 = 后撤速度期望值） */
	UPROPERTY(EditAnywhere, Category = "Retreat", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float RetreatDistance = 400.0f;
};
