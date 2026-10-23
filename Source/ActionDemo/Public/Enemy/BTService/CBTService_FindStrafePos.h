// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "CBTService_FindStrafePos.generated.h"

/**
 * 横移圆弧落点服务：以目标为圆心、当前敌我 2D 距离为半径，把"目标→自己"方向
 * 绕 Z 轴旋转 StrafeAngleDeg（StrafeLeft 键定正负号）得到等距环绕点，投影 navmesh
 * 后写入 MoveToPos 键——树上 MoveTo 绑同一键并勾 Observe Blackboard Value，
 * 落点随每 Interval 刷新即得实时弧线轨迹（对应截图 BTS_FindRightPos 的圆弧强化版）。
 *
 * 等距是关键设计：横移本身不改变敌我距离，AI 不会自己走出交战缓冲带
 * （[进入, 退出] 滞后区间由树上黑板装饰器 + Observer Aborts 维持），
 * 只有目标主动逼近/拉开时才因距离越带而切分支——直线横移走 500 后距离早变了，
 * 会自己触发分支切换抖动，这是不照抄截图"右向量 × 距离"直线算法的原因。
 */
UCLASS()
class ACTIONDEMO_API UCBTService_FindStrafePos : public UBTService
{
	GENERATED_BODY()

public:
	UCBTService_FindStrafePos();

protected:
	virtual void OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

	/** 计算横移圆弧落点并写入 MoveToPos 键（无目标/无受控 Pawn 时保留旧值） */
	void RefreshStrafePos(UBehaviorTreeComponent& OwnerComp);

	/** 目标 Actor 读入的黑板键（Object；与 UpdateTargetInfo 的 TargetActorKey 指同一键） */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector TargetActorKey;

	/** 横移方向读入的黑板键（Bool；CBTTask_RandomStrafeDirection 写同一键） */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector StrafeLeftKey;

	/** 落点写出的黑板键（Vector；树上 MoveTo 绑定同一键，须勾 Observe Blackboard Value） */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector MoveToPosKey;

	/** 每次 Interval 落点绕目标旋转的角度（度；配合 0.5s 间隔 = 环绕角速度，30°/0.5s ≈ 60°/s） */
	UPROPERTY(EditAnywhere, Category = "Strafe", meta = (ClampMin = "1.0", ClampMax = "180.0"))
	float StrafeAngleDeg = 30.0f;

	/** 环绕半径下限（cm）：目标贴近到重叠方向退化时，至少保持这个距离绕圈而非原地打转 */
	UPROPERTY(EditAnywhere, Category = "Strafe", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float MinStrafeRadius = 200.0f;
};
