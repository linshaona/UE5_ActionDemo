// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/Enemy/CEnemyNormalAttack.h"
#include "CEnemyDashAttack.generated.h"

/**
 * 敌人突进攻击：在普攻（蒙太奇播放+命中结算）之上叠加一次突进位移。
 * 本类是突进骨架：目标解析（最近玩家）、30Hz 退出轮询、收招跳 section、Attacking 标签流程。
 * 位移形态由子类经两个钩子定制：
 * - LaunchDashMovement：发起位移（基类默认=CustomArc 弧线 Launch，目标中途移动不跟踪，
 *   飞行时长由弧线数学决定；子类示例=直线加速/抛物线顶点下砸）。
 * - UpdateDashMovement：随退出轮询同 tick 的推进钩子（权威端），直线加速写速度、
 *   顶点拦截转下砸等；钩子内可触发 HandleDashExit（如卡墙退出）。
 * 蒙太奇本体无需 root motion。距离门禁/落点回收等战术决策由后续行为树负责，GA 内不做。
 *
 * 退出机制（"什么时候收招"由最先满足的一条触发）：
 * 1. 【命中退出】父类 OnAttackHit_Implementation 结算后跳到 End section（蒙太奇里需配攻击
 *    判定通知；只在 Payload.Target 有效时触发——挥空不断招）；
 * 2. 【距离退出】服务器 30Hz 轮询当前坐标与突进起点的水平距离，达到 MaxDashDistance 即跳 End
 *    （用 Dist2D：弹道含 Z 分量，3D 距离会因弧顶抬升提前触发）；
 * 3. 【落地退出】同一轮询里检测移动模式 空中->地面 的跳变，落地即跳 End。
 *    不用 MovementMode 委托：动态多播委托不支持 AddUObject，轮询更稳且零绑定泄漏风险。
 *
 * 三条都汇到 HandleDashExit：跳 section 后由蒙太奇自然播完尾段，结束仍走父类
 * OnMontageCompleted -> EndAbility，由父类统一摘除 Attacking 状态标签——
 * 不在此直接 EndAbility，保证收招动画播完且状态标签配平。
 */
UCLASS()
class ACTIONDEMO_API UCEnemyDashAttack : public UCEnemyNormalAttack
{
	GENERATED_BODY()

public:
	UCEnemyDashAttack();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	                             const FGameplayAbilityActorInfo* ActorInfo,
	                             const FGameplayAbilityActivationInfo ActivationInfo,
	                             const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle,
	                        const FGameplayAbilityActorInfo* ActorInfo,
	                        const FGameplayAbilityActivationInfo ActivationInfo,
	                        bool bReplicateEndAbility,
	                        bool bWasCancelled) override;

protected:

	/** 解析突进目标：取最近玩家（即发动 GA 时的玩家位置；接 AI 黑板目标后在此替换） */
	AActor* ResolveDashTarget(const FGameplayAbilityActorInfo* ActorInfo) const;

	/** 黑板锁点解析：开关开启且 Vector 键有效非零时返回 true 写 OutLockLocation（Wraith ResolveAimLocation 同款惯例） */
	bool ResolveDashLockLocation(FVector& OutLockLocation) const;

	/** 位移发起钩子：按子类弹道语义解算并发起位移（默认=CustomArc 弧线 Launch）。
	 *  返回 false 表示解算失败/无法发起，基类统一 HandleDashExit("SolveFailed") 收招 */
	virtual bool LaunchDashMovement(ACharacter* DashCharacter, const FVector& StartLoc, const FVector& TargetLoc);

	/** 弹道推进钩子（权威端，随退出轮询同 tick 调用，DeltaSeconds=距上 tick 世界时间差）：
	 *  直线加速写速度、顶点拦截转下砸等。钩子内可触发 HandleDashExit（如卡墙退出） */
	virtual void UpdateDashMovement(float DeltaSeconds) {}

	/** 命中事件：先转发父类统一结算，命中有效目标即收招（挥空不退出） */
	virtual void OnHitEventReceived(FGameplayEventData Payload) override;

	/** 突进进度轮询（Timer 30Hz 驱动，仅权威端做判定）：推进钩子 + 距离退出 + 落地退出 */
	void OnDashProgressTick();

	/** 三条退出条件共用的收招入口：幂等，只在突进进行中生效 */
	virtual void HandleDashExit(const FString& Reason);

	/** 是否仍在突进（已发起 + 未收招 + 能力仍激活） */
	bool IsDashInProgress() const;

public:
	/** 弹道弧度参数（0=贴地直线，1=高抛；越大弧顶越高、滞空越久） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Dash", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DashArcParam = 0.5f;

	/** 最大突进距离 (cm，水平)：达到即跳 End section 收招；<=0 表示不限距（只靠命中/落地退出） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Dash", meta = (ClampMin = "0.0"))
	float MaxDashDistance = 800.0f;

	/** 收招跳转的 section 名（蒙太奇内必须存在，否则静默不跳） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Dash")
	FName DashEndSection = FName("End");

	/** 命中有效目标时是否收招（关掉则命中不打断突进，只靠距离/落地退出） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Dash")
	bool bExitOnHit = true;

	/** 达到最大距离时是否收招 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Dash")
	bool bExitOnMaxDistance = true;

	/** 落地时是否收招（弹道突进含滞空段，落地即弧线走完） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Dash")
	bool bExitOnLand = true;

	/** 突进硬超时 (秒)：到点强制收招，防"贴地无滞空 + 距离未达 + 未命中"时永远退不出；<=0 关闭 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Dash", meta = (ClampMin = "0.0"))
	float DashMaxDuration = 3.0f;

	/** 黑板锁点直读：开启后优先按 DashLockLocationKeyName 读黑板 Vector 键作为突进目标点
	 *  （BT 侧服务负责写快照/清键——一次决策的多段突进冲同一点）；键无效/零向量回退最近玩家解析 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Dash")
	bool bUseBlackboardDashLockLocation = false;

	/** 锁点黑板键名（Vector 键；零向量=无锁约定） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Dash", meta = (EditCondition = "bUseBlackboardDashLockLocation", EditConditionHides))
	FName DashLockLocationKeyName = "DashLockLocation";

private:
	/** 距离/落地判定轮询定时器 */
	FTimerHandle DashProgressTimerHandle;

	/** 突进起点（激活瞬间记录，距离判定基准） */
	FVector DashStartLocation = FVector::ZeroVector;

	/** 突进开始时的世界时间（超时兜底基准） */
	float DashStartTime = 0.0f;

	/** 上次推进 tick 的世界时间（推进钩子 DeltaSeconds 基准） */
	float LastDashTickTime = 0.0f;

	/** 本次激活是否已发起突进（未发起时不做任何判定） */
	bool bDashLaunched = false;

	/** 是否已收招（幂等闸门：三条退出条件只生效一次） */
	bool bDashExited = false;

	/** 轮询中是否已观察到滞空（用于识别 空中->地面 的落地跳变） */
	bool bObservedAirborne = false;
};
