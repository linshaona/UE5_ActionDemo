// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Damage/CDamageTypes.h"
#include "CCombatDamageLibrary.generated.h"

/**
 * 战斗伤害与打击反馈统一分发静态库 (Combat Damage & Feedback Dispatcher)
 */
UCLASS()
class ACTIONDEMO_API UCCombatDamageLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * 统一向目标施加伤害（组装 GAS Spec、注入动作值/蓄力倍率、触发卡肉顿帧）
	 * @param DamageParams 伤害描述参数结构体
	 * @return 是否成功施加伤害
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Damage")
	static bool ApplyDamageEffect(const FCDamageEffectParams& DamageParams);

	/**
	 * 触发攻击双方的卡肉顿帧 (HitStop)
	 * @param Attacker 攻击发起者
	 * @param Victim 被命中受击者
	 * @param Duration 顿帧持续时长（秒）
	 * @param TimeDilation 顿帧期间的时间膨胀系数（默认 0.05）
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Feedback")
	static void TriggerHitStop(AActor* Attacker, AActor* Victim, float Duration, float TimeDilation = 0.05f);

	// 注：击飞表现与状态收编在 UCCombatDamageLibrary::ApplyKnockupLaunch + UCGC_Knockup——
	// KnockUp/BlowAway 命中时服务端施加向后位移（力度 = 受击者基础速度 × 攻击挡位倍率，
	// 水平/垂直同乘）并套无限时长技能锁 GE（Abilities.State.Knockdown）：解锁由起身蒙太奇
	// 末尾的 UCNotify_KnockupRecover 服务端触发，死亡/复活/超时 Timer 兜底清理；全端由
	// 角色 KnockupCueTag 指向的 cue（每类型一张）播放击飞蒙太奇；无敌由蒙太奇上的 UCInvincibleWindow 精确承载
	UFUNCTION(BlueprintCallable, Category = "Combat|Feedback")
	static void ApplyKnockupLaunch(AActor* Victim, const AActor* Attacker, EKnockupTier Tier = EKnockupTier::Medium);
};
