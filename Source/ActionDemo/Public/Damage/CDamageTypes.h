// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Engine/EngineTypes.h"
#include "CDamageTypes.generated.h"

class UGameplayEffect;

/**
 * 攻击受击强弱与物理表现等级（用于驱动受击动画、物理浮空/击退与硬直状态机）
 */
UENUM(BlueprintType)
enum class EHitReactionLevel : uint8
{
	Light       UMETA(DisplayName = "Light (轻受击/轻微硬直)"),
	Medium      UMETA(DisplayName = "Medium (中受击/明显退后)"),
	Heavy       UMETA(DisplayName = "Heavy (重受击/大退硬直)"),
	KnockDown   UMETA(DisplayName = "KnockDown (就地扫倒/失衡倒地)"),
	KnockUp     UMETA(DisplayName = "KnockUp (挑飞/垂直浮空可追击)"),
	BlowAway    UMETA(DisplayName = "BlowAway (击飞/水平向后大击飞翻滚)"),
	None        UMETA(DisplayName = "None")
};

/**
 * 大击杀死亡的致死伤害阈值：致死伤害 >= 该值，或致死一击的受击等级 >= Heavy 时，
 * 死亡表现按大击杀死亡 (Large Death, AM_Large_Death) 处理（见 UCBaseAttributeSet::TryTriggerDeath）
 */
constexpr float CLargeDeathDamageThreshold = 50.0f;

/**
 * 统一的伤害描述参数包 (Damage Context & Params)
 * 封装动作值、蓄力加成、卡肉顿帧与碰撞信息，解耦具体 Ability 与通用结算
 */
USTRUCT(BlueprintType)
struct ACTIONDEMO_API FCDamageEffectParams
{
	GENERATED_BODY()

	/** 伤害发起者 Actor (例如玩家或怪物) */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	TWeakObjectPtr<AActor> SourceActor = nullptr;

	/** 命中受击目标 Actor */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	TWeakObjectPtr<AActor> TargetActor = nullptr;

	/** 扫掠/射线碰撞检测结果（包含命中点、碰撞法线等） */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	FHitResult HitResult;

	/** 动作基础伤害 / 动作值 (Base Motion Value, 注入 SetByCaller.Data.Damage.Base) */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	float BaseDamage = 10.0f;

	/** 蓄力完成度/增伤倍率 (普攻为 1.0，重蓄力等为 1.0 ~ N, 注入 SetByCaller.Data.Damage.ChargeMultiplier) */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	float ChargeMultiplier = 1.0f;

	/** 破韧值 / 破防削韧值 (用于削减目标的架势槽/韧性, 注入 SetByCaller.Data.Damage.Poise) */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	float PoiseDamage = 10.0f;

	/** 卡肉顿帧时长 (秒，例如 0.05s ~ 0.12s，0 表示不卡肉) */
	UPROPERTY(BlueprintReadWrite, Category = "Damage|Feedback")
	float HitStopDuration = 0.05f;

	/** 卡肉顿帧时的时间膨胀系数 (0.01 ~ 0.1，越小卡肉感越强) */
	UPROPERTY(BlueprintReadWrite, Category = "Damage|Feedback")
	float HitStopTimeDilation = 0.05f;

	/** 受击动作等级反馈 (轻/重/击倒) */
	UPROPERTY(BlueprintReadWrite, Category = "Damage|Feedback")
	EHitReactionLevel HitReaction = EHitReactionLevel::Light;

	/** 统一使用的基础伤害 GE 类 (通常全局配置统一的 GE_Damage_Base) */
	UPROPERTY(BlueprintReadWrite, Category = "Damage|GAS")
	TSubclassOf<UGameplayEffect> DamageEffectClass = nullptr;

	FCDamageEffectParams()
		: SourceActor(nullptr)
		, TargetActor(nullptr)
		, BaseDamage(10.0f)
		, ChargeMultiplier(1.0f)
		, PoiseDamage(10.0f)
		, HitStopDuration(0.05f)
		, HitStopTimeDilation(0.05f)
		, HitReaction(EHitReactionLevel::Light)
		, DamageEffectClass(nullptr)
	{
	}
};
