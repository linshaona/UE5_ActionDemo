// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "CBTService_LockedTarget.generated.h"

/**
 * 节点实例记忆：保存进入前的移动旋转配置，退出时恢复。
 * 与 FaceTarget 同构：interval 调度数据存在引擎 NodeMemory 负偏移的 special block，
 * 不在本实例记忆里，无需继承 FBTAuxiliaryMemory。
 */
struct FBTLockedTargetMemory
{
	uint8 bSavedRotationMode : 1;       // 是否已保存（防重复保存/重复恢复）
	uint8 bSavedOrientToMovement : 1;   // 进入前 bOrientRotationToMovement 的原值
	uint8 bSavedUseControllerDesiredRotation : 1; // 进入前 bUseControllerDesiredRotation 的原值
	uint8 bTurnTaskControlsFacing : 1;
	uint8 bCanStepDuringTurn : 1;
	float TurnStepSide;
	FVector2f TurnStartLocation;
};

/**
 * 锁定目标服务：把玩家锁定（LockOn）时的旋转模式搬到 AI 角色上。
 *
 * 玩家锁定态的旋转三件套（UCCharacterMovementComponent::UpdateRotationMode 锁定分支）：
 *   bOrientRotationToMovement=false（移动不带转向，横移不拧身体）
 *   + bUseControllerDesiredRotation=true（胶囊面朝"注视方向"）
 *   + 动画方向混合出侧移/后退步。
 * 敌人没有玩家输入与相机，"注视方向"由本服务逐帧写：
 *   1) Actor yaw 恒速插向目标（同 FaceTarget 语义，经 Actor 复制同步各端）；
 *   2) AIController->SetControlRotation 同步同一 yaw——CMC 的
 *      bUseControllerDesiredRotation 每次移动更新都吃 ControllerRotation，
 *      不写它的话胶囊朝向只会停在进入时的角度。
 *
 * 与 FaceTarget 的区别：FaceTarget 只转 yaw 不动 CMC 开关（原地面向）；
 * 本服务模拟完整玩家锁定姿态（面向目标 + 移动方向解耦），适合 Boss 对峙走位
 * 需要播八向方向混合动画（迁移动画蓝图的 Idle/Jogs CalDirection 混合）的场景。
 *
 * BT 仅服务器执行；模拟端 CMC 不跑 PhysicsRotation，旋转经 ReplicatedMovement
 * 平滑同步。Interval 必须为 0（逐帧 tick）——转向平滑的前提。
 */
UCLASS()
class ACTIONDEMO_API UCBTService_LockedTarget : public UBTService
{
	GENERATED_BODY()

public:
	UCBTService_LockedTarget();
	static bool IsTurnTaskControllingFacing(const UBehaviorTreeComponent& OwnerComp);

protected:
	virtual void OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual void OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual uint16 GetInstanceMemorySize() const override;

	/** 把自身 yaw 与 ControlRotation 朝目标方向恒速插值一步（无目标/与目标重叠时保持当前朝向） */
	void LockedFaceTarget(UBehaviorTreeComponent& OwnerComp, FBTLockedTargetMemory& Memory, float DeltaSeconds);

	/** 目标 Actor 读入的黑板键（Object；与 UpdateTargetInfo 的 TargetActorKey 指同一键） */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector TargetActorKey;

	/** 转向速率（度/秒）：yaw 逼近目标方向的恒定角速度 */
	UPROPERTY(EditAnywhere, Category = "Lock", meta = (ClampMin = "1.0", ClampMax = "1440.0", ForceUnits = "deg/s"))
	float FaceTurnRate = 360.0f;

	/** 是否同步 ControlRotation（bUseControllerDesiredRotation=true 时 CMC 靠它定朝向，保持开启） */
	UPROPERTY(EditAnywhere, Category = "Lock", AdvancedDisplay)
	bool bSyncControlRotation = true;

	/** 仅在角色水平移动（Velocity.Size2D() >= 10）时执行转向与控制器期望旋转，避免静止发呆时脚不动原地滑步旋转 */
	UPROPERTY(EditAnywhere, Category = "Lock")
	bool bOnlyRotateWhenMoving = true;
};
