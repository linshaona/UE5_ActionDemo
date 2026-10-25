// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "CBTService_UpdateTargetInfo.generated.h"

/**
 * 战斗目标信息服务：解析当前目标并写入黑板三键（Actor/距离/位置），
 * 供 Boss 行为树做距离门控（黑板算术装饰器 Less/Greater 对距离键比较）
 * 与目标存在性门控（Enemy 键 Is Set 装饰器）。
 *
 * 现状基线：全项目感知回调为空、无仇恨链——普通敌人 BT 是"无目标节奏化攻击"。
 * 本服务只挂在 Boss 行为树上，自带目标解析（不动基类控制器、不改普通敌人基线）：
 * 1. 优先取控制器 Perception 当前感知到的最近可伤目标（CanDamage 过滤，阵营语义正确）；
 * 2. 感知为空时兜底取最近存活玩家 Pawn（单机/联机通用——Boss 开战必有玩家，无潜行机制）。
 * 目标丢失时清空 Actor 键、距离写 -1、位置写零向量——树上 Is Set / 算术装饰器自然失效。
 *
 * 招式冷却配合引擎 BTDecorator_Cooldown（每节点独立配置），v1 招式选择 = 优先级 + 距离 + 冷却。
 */
UCLASS()
class ACTIONDEMO_API UCBTService_UpdateTargetInfo : public UBTService
{
	GENERATED_BODY()

public:
	UCBTService_UpdateTargetInfo();

	/**
	 * 共享目标解析：感知优先收集当前感知中的可伤目标，为空时兜底收集全部存活玩家 Pawn。
	 * 本服务写黑板与远程弹体（爆炸弹 WaitStrike 起飞锁定）共用同一逻辑——目标语义单一事实源。
	 * @param QueryActor 发起查询的 Actor（以其控制器做感知、以其做 CanDamage 发起方）
	 * @param bPerceptionFirst 是否优先控制器 Perception 当前感知目标
	 * @param bFallbackNearestPlayer 感知为空时是否兜底存活玩家
	 * @return 有效目标列表（可能为空；调用方自行取最近/随机）
	 */
	static TArray<AActor*> CollectViableTargets(AActor* QueryActor,
	                                            bool bPerceptionFirst = true,
	                                            bool bFallbackNearestPlayer = true);

	/**
	 * 共享目标落点抽取：从候选目标中按选择规则取一个，其位置周围 ScatterRadius 水平面内
	 * 均匀随机取落点（角度均匀 + 半径开方防中心聚簇）——WaitStrike 起飞锁定与
	 * 悬停朝向共用同一选点公式，目标语义单一事实源。
	 * @param QueryActor 发起查询的 Actor（CollectViableTargets 的查询方）
	 * @param FromLocation 距离基准点（"最近"规则以此为原点量距离）
	 * @param bPickNearest true=取离 FromLocation 最近目标（WaitStrike 悬停朝向语义）；false=均匀随机（弹幕分摊语义）
	 * @param ScatterRadius 落点散布半径 (cm，<=0 = 精确取目标位置)
	 * @param bOutHasTarget 是否抽到有效目标（false 时 OutLocation 为零向量）
	 * @return 抽取的落点（无目标时零向量）
	 */
	static FVector PickTargetStrikeLocation(AActor* QueryActor, const FVector& FromLocation,
	                                        bool bPickNearest, float ScatterRadius,
	                                        bool& bOutHasTarget);

protected:
	virtual void OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

	/** 解析目标并写入三个黑板键 */
	void RefreshTargetInfo(UBehaviorTreeComponent& OwnerComp);

	/** 目标写出的黑板键（Object/Actor；Is Set 装饰器用它门控"有目标才出招"） */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector TargetActorKey;

	/** 目标距离写出的黑板键（Float，单位 cm；黑板算术装饰器 Less/Greater 做距离门控） */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector TargetDistanceKey;

	/** 目标位置写出的黑板键（Vector；树上 MoveTo / 朝向任务可直接绑它） */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector TargetLocationKey;

	/** 是否优先用控制器 Perception 当前感知目标（关掉则直接走最近玩家解析） */
	UPROPERTY(EditAnywhere, Category = "Target")
	bool bUsePerceptionFirst = true;

	/** 感知为空时是否兜底取最近存活玩家 Pawn（关掉则纯感知驱动，无目标即静默待机） */
	UPROPERTY(EditAnywhere, Category = "Target")
	bool bFallbackToNearestPlayer = true;

	/** 是否优先威胁档（伤害仇恨，UCThreatComponent，Boss 默认开组件开关）：威胁最高者为目标，
	 *  组件未挂/未启用/威胁表空时回落感知档与最近玩家档。滞回防抖（切换阈值/最短锁定）在组件内 */
	UPROPERTY(EditAnywhere, Category = "Target")
	bool bUseThreatPriority = true;
};
