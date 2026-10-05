// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Volume.h"
#include "CPatrolZone.generated.h"

/**
 * 巡逻区域体积（关卡摆放，笔刷可捏任意形状）：敌人 AI 的巡逻锚与 leash 边界。
 * 摆放约定：区域应落在连通的 navmesh 上（若内部跨断开孤岛，随机点可能无法寻路，
 * MoveTo 失败后由巡逻分支重取自愈）；敌人由 Controller 的 PatrolZone 属性逐实例指认
 */
UCLASS()
class ACTIONDEMO_API ACPatrolZone : public AVolume
{
	GENERATED_BODY()

public:
	/** 区域内随机取一个导航可达点：Bounds 内拒绝采样 → 体内判定 → 投影 navmesh；
	 *  全部尝试失败返回 false（调用方保留旧目标点） */
	bool GetRandomNavigablePoint(class UNavigationSystemV1* NavSys, struct FNavLocation& OutPoint) const;

	/** 点到巡逻区域的距离（体内为 0；体外为到包围盒的距离）——leash 越界判定用 */
	float GetDistanceOutside(const FVector& Point) const;

protected:
	/** 单次取点最大尝试次数（不规则形状拒绝率高，取不到时调用方保留旧点） */
	UPROPERTY(EditAnywhere, Category = "Patrol", meta = (ClampMin = "1"))
	int32 MaxSampleAttempts = 10;

	/** 采样点吸附 navmesh 的水平搜索范围 */
	UPROPERTY(EditAnywhere, Category = "Patrol", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float NavMeshSnapExtent = 200.0f;
};
