// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "CBTService_FaceTarget.generated.h"

/**
 * 节点实例记忆：保存进入前的移动旋转配置，退出时恢复。
 * 注意 interval 调度数据（NextTickRemainingTime/AccumulatedDeltaTime）不在这里——
 * bTickIntervals 服务的那份存在 NodeMemory 负偏移的 special block（引擎 GetSpecialNodeMemory
 * 语义），与本实例记忆互不相干，故无需继承 FBTAuxiliaryMemory。
 */
struct FBTFaceTargetMemory
{
	uint8 bSavedOrientToMovement : 1; // 是否已保存（防重复保存/重复恢复）
	uint8 bSavedOrientValue : 1;      // 进入前 bOrientRotationToMovement 的原值
};

/**
 * 对峙面向服务：分支激活期间持续转向目标（脸盯玩家、身体横移）。
 *
 * 根因：CBaseEnemyCharacter 全敌人 bOrientRotationToMovement=true + 不用控制器 yaw，
 * 朝向永远跟随移动方向——横移落点（FindLinearStrafePos）的移动方向是侧向直线，
 * Boss 对峙横移时脸朝移动方向而不是玩家。本服务只在激活期间接管朝向：关掉
 * OrientRotationToMovement，逐帧把自身 yaw 以 FaceTurnRate 恒速转向目标；分支退出
 * （Observer Aborts / 超时 / 目标丢失 / 树停止）时恢复进入前的配置，出招等其余分支零影响。
 *
 * BT 仅服务器执行，yaw 走 Actor 常规复制到各端；模拟端 CMC 不跑 PhysicsRotation，
 * 旋转经 ReplicatedMovement 平滑同步，不会与各端 OrientRotationToMovement 打架。
 * 普通敌人树不挂本服务不受影响。Interval 必须为 0（逐帧 tick）——转向平滑的前提，
 * 树上实例化本服务时勿改 Interval。
 */
UCLASS()
class ACTIONDEMO_API UCBTService_FaceTarget : public UBTService
{
	GENERATED_BODY()

public:
	UCBTService_FaceTarget();

protected:
	virtual void OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual void OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual uint16 GetInstanceMemorySize() const override;

	/** 把自身 yaw 朝目标方向恒速插值一步（无目标/与目标重叠时保持当前朝向） */
	void FaceTarget(UBehaviorTreeComponent& OwnerComp, float DeltaSeconds);

	/** 目标 Actor 读入的黑板键（Object；与 UpdateTargetInfo 的 TargetActorKey 指同一键） */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector TargetActorKey;

	/** 转向速率（度/秒）：yaw 逼近目标方向的恒定角速度 */
	UPROPERTY(EditAnywhere, Category = "Face", meta = (ClampMin = "1.0", ClampMax = "1440.0", ForceUnits = "deg/s"))
	float FaceTurnRate = 360.0f;

	/** 仅在角色水平移动（Velocity.Size2D() >= 10）时执行转向，避免静止发呆时脚不动原地滑步旋转 */
	UPROPERTY(EditAnywhere, Category = "Face")
	bool bOnlyRotateWhenMoving = true;
};
