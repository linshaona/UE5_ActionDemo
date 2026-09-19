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

	/**
	 * 触发受击击退/击飞物理位移
	 * @param Victim 受击目标
	 * @param KnockbackDirection 击退世界方向向量
	 * @param ImpulseStrength 击退力度 (例如 800.0f)
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Feedback")
	static void ApplyKnockback(AActor* Victim, const FVector& KnockbackDirection, float ImpulseStrength);

	/**
	 * 按受击等级施加击飞位移并置位击飞状态（服务端调用）
	 * KnockUp 纵向挑飞、BlowAway 水平大击飞，其余等级不产生位移
	 * @param Victim 受击目标
	 * @param AttackDirection 击退方向（受击者被推离的方向，通常为 攻击者→受击者 的水平方向）
	 * @param ReactionLevel 受击等级
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Feedback")
	static void ApplyReactionLaunch(AActor* Victim, const FVector& AttackDirection, EHitReactionLevel ReactionLevel);
};
