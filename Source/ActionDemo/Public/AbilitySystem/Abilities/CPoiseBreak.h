// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "CBaseAbility.h"
#include "CPoiseBreak.generated.h"

class UAbilityTask_WaitDelay;

/**
 * 破韧倒地 GA（韧性槽归零触发的地面倒地；玩家与敌人共用同一技能类，服务器权威）
 *
 * 触发：UCBaseAttributeSet 检测削韧累加至 MaxPoise 后派发 Event.Combat.PoiseBreak，AbilityTriggers 激活本技能。
 * 流程：套无限时长 KnockdownState 锁 GE（与击飞共用配置：授予 Abilities.State.Knockdown 硬闸技能，
 *       句柄记角色 + 8s 超时兜底）→ UCKnockdownRecover GE 破韧瞬间清零韧性累加（注入 -MaxPoise，
 *       走 GE 才复制到各端，UI 韧性条立即回满）→ ExecuteGameplayCue(KnockdownCueTag) 广播倒地表现
 *       （UCGC_Knockdown 各端本地锁移动/播蒙太奇/起身定时器）→ WaitDelay(倒地时长) 到期：
 *       ClearKnockdownState 解锁（锁内削韧被 ExecCalc 跳过，起身满条重来）。
 *
 * 边界：致死一击不破韧（属性集判定）；已在击飞/倒地锁中不重复触发（tag 去重 + 本技能二次守卫）；
 *       倒地中被打死 → GA_Dead 的 CancelAllAbilities 取消本技能，死亡边沿清锁与表现，兜底成立
 */
UCLASS()
class ACTIONDEMO_API UCPoiseBreak : public UCBaseAbility
{
	GENERATED_BODY()

public:
	UCPoiseBreak();

	/** 破韧倒地持续时长（服务器权威配置：随 cue 参数下发给各端表现定时器，同时驱动本 GA 的复位/解锁计时；
	 *  玩家/敌人各自的 BP 子类在此按角色调值，角色蓝图不参与破韧配置） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Knockdown", meta = (ForceUnits = "s"))
	float KnockdownDuration = 2.5f;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	/** 倒地时长到期：韧性复位（GE）+ 解除击飞/倒地锁 */
	UFUNCTION()
	void OnKnockdownDurationElapsed();

private:
	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitDelay> WaitKnockdownTask;
};
