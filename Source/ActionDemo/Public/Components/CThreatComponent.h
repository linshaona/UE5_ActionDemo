// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CThreatComponent.generated.h"

/**
 * 威胁（伤害仇恨）组件：记录"谁在对我造成伤害"，指数衰减模型，为 Boss 目标选择提供威胁档。
 *
 * 数据归属：威胁是每个敌人自己的状态（谁对我打了多少），挂在被击者身上；
 * 全链路只在服务器使用——写入在伤害库（权威端结算），消费在 BT Service（行为树仅服务器），
 * 零复制需求。组件恒记录（普通敌人也记，无人消费而已），是否参与目标选择由
 * bThreatTargetingEnabled 决定（CBossEnemy ctor 开启，照 bAttackHitArmor 先例）。
 *
 * 衰减模型（2026-10-25 用户裁决，替代硬滑动窗口）：懒衰减零 tick——每条记录存
 * (累计值, 最后记录时间)，读取时按半衰期折算 Value × 2^(-Δt/HalfLife)，老伤害逐渐遗忘、
 * 最近伤害权重大，无硬窗口边界处伤害突失引发的莫名转头。
 *
 * 防抖（不配则两人伤害接近时 Boss 抖头）：切换滞回——新目标折算威胁 ≥ 当前目标 ×
 * ThreatSwitchRatio 且已过最短锁定时长才切换；当前目标死亡/失效立即降级。
 * 削韧不计入威胁（用户裁决 2026-10-25）。
 */
UCLASS(ClassGroup = (ActionDemo), meta = (DisplayName = "Threat Component"))
class ACTIONDEMO_API UCThreatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCThreatComponent();

	/**
	 * 记录一笔伤害（伤害库 ApplyDamageEffect 结算成功处调用，仅权威端路径）：
	 * 该来源旧值先按经过时间折算到当前，再累加新伤害
	 */
	void ReportDamage(AActor* Source, float Amount);

	/**
	 * 解析当前优先目标（含滞回）：
	 * 遍历威胁表取折算后最高者（过滤指针无效/死亡/衰减殆尽的表项并清理），
	 * 与组件内记录的当前目标做滞回比较（新目标 ≥ 当前 × ThreatSwitchRatio 且过最短锁定）。
	 * 返回 nullptr = 表空/全部无效，调用方回落既有解析档
	 */
	AActor* GetPreferredTarget();

	/** 清空威胁表（脱战/区域重置等时机；表项失效的日常清理在 GetPreferredTarget 内做） */
	void ClearAllThreat();

	/** 威胁目标选择消费开关：true 时 BT Service 的威胁档生效（Boss 默认开，普通敌人仅记录） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Threat")
	bool bThreatTargetingEnabled = false;

	/** 威胁半衰期（秒，2026-10-25 用户裁决默认 5，勿硬编码）：老伤害按 2^(-Δt/HalfLife) 遗忘 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Threat", meta = (ClampMin = "0.1"))
	float ThreatHalfLife = 5.0f;

	/** 切换滞回阈值：新目标折算威胁 ≥ 当前目标 × 该值才允许换目标（防伤害接近时抖头） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Threat", meta = (ClampMin = "1.0"))
	float ThreatSwitchRatio = 1.2f;

	/** 最短锁定时长（秒）：锁定后这段时间内不切换（当前目标死亡/失效除外） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Threat", meta = (ClampMin = "0.0"))
	float ThreatMinLockTime = 3.0f;

private:
	/** 单条威胁记录：累计值 + 最后记录时刻（读取时懒折算，不落盘中间态） */
	struct FThreatEntry
	{
		float Value = 0.0f;
		double LastChangeTime = 0.0;
	};

	/** 读取时折算：Value × 2^(-Elapsed/HalfLife) */
	float GetDecayedValue(const FThreatEntry& Entry, double Now) const;

	/** 威胁表：来源 → 记录（来源死亡/失效由 GetPreferredTarget 清理） */
	TMap<TWeakObjectPtr<AActor>, FThreatEntry> ThreatMap;

	/** 当前锁定的威胁目标（滞回比较基准） */
	TWeakObjectPtr<AActor> CurrentThreatTarget;

	/** 锁定释放时刻（GetWorldTimeSeconds，最短锁定时长届满） */
	double LockReleaseTime = 0.0;
};
