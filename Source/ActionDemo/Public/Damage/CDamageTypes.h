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
 * 击飞强度挡位（攻击 GA 在受击等级为 KnockUp/BlowAway 时选择，
 * 决定本次击飞物理力度相对受击者基础配置的倍率，中挡 = 原配置手感）
 */
UENUM(BlueprintType)
enum class EKnockupTier : uint8
{
	Small   UMETA(DisplayName = "Small (小击飞)"),
	Medium  UMETA(DisplayName = "Medium (中击飞/默认)"),
	Large   UMETA(DisplayName = "Large (大击飞)")
};

/**
 * 击飞挡位速度倍率（中挡 = 1.0 即受击者基础配置手感；数值写死在此处，调手感改代码）。
 * 同时作用于水平与垂直分量，只影响击飞位移，不耦合伤害/破韧/顿帧
 */
namespace CKnockupTiers
{
	constexpr float SmallMultiplier = 0.6f;
	constexpr float MediumMultiplier = 1.0f;
	constexpr float LargeMultiplier = 1.5f;

	constexpr float GetMultiplier(const EKnockupTier Tier)
	{
		switch (Tier)
		{
		case EKnockupTier::Small:  return SmallMultiplier;
		case EKnockupTier::Large:  return LargeMultiplier;
		case EKnockupTier::Medium:
		default:                   return MediumMultiplier;
		}
	}
}

/**
 * 击飞蒙太奇段名约定（UCGC_Knockup 播放 Start 段，落地跳 End 段；
 * Start→Loop 与 Loop→Loop 的自循环衔接在蒙太奇资产的 CompositeSections 内配置）
 */
namespace CKnockupSections
{
	constexpr const TCHAR* Start = TEXT("Start");
	constexpr const TCHAR* Loop = TEXT("Loop");
	constexpr const TCHAR* End = TEXT("End");
}

/**
 * 破韧倒地蒙太奇段名约定（UCGC_Knockdown 播放整段，倒地期间 Loop 自循环，
 * 倒地时长到期跳 End 段起身；Start→Loop 与 Loop→Loop 的自循环衔接在蒙太奇资产的 CompositeSections 内配置）
 */
namespace CKnockdownSections
{
	constexpr const TCHAR* Start = TEXT("Start");
	constexpr const TCHAR* Loop = TEXT("Loop");
	constexpr const TCHAR* End = TEXT("End");
}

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

	/** 削韧值 (累加进目标韧性槽，达到 MaxPoise 触发破韧倒地；注入 SetByCaller.Data.Damage.Poise) */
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

	/** 击飞强度挡位 (仅 HitReaction 为 KnockUp/BlowAway 时生效，倍率乘入击飞水平/垂直速度) */
	UPROPERTY(BlueprintReadWrite, Category = "Damage|Feedback")
	EKnockupTier KnockupTier = EKnockupTier::Medium;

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
		, KnockupTier(EKnockupTier::Medium)
		, DamageEffectClass(nullptr)
	{
	}
};
