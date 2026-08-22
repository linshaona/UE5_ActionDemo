// make by linshao

#include "Damage/CDamageExecutionCalculation.h"
#include "AbilitySystem/CBaseAttributeSet.h"
#include "GameplayTags/Tags.h"

/** 捕获属性定义结构体 */
struct FCDamageExecutionStatics
{
	// 捕获受击目标的防御力
	DECLARE_ATTRIBUTE_CAPTUREDEF(Defense);
	// 捕获受击目标的生命值
	DECLARE_ATTRIBUTE_CAPTUREDEF(Health);

	FCDamageExecutionStatics()
	{
		// Target 防御力：不使用快照 (Snapshot = false)，取命中结算时刻的实时属性
		DEFINE_ATTRIBUTE_CAPTUREDEF(UCBaseAttributeSet, Defense, Target, false);

		// Target 生命值：不使用快照
		DEFINE_ATTRIBUTE_CAPTUREDEF(UCBaseAttributeSet, Health, Target, false);
	}
};

static const FCDamageExecutionStatics& DamageExecutionStatics()
{
	static FCDamageExecutionStatics DStatics;
	return DStatics;
}

UCDamageExecutionCalculation::UCDamageExecutionCalculation()
{
	// 注册需要从 Target 上捕获的属性
	RelevantAttributesToCapture.Add(DamageExecutionStatics().DefenseDef);
	RelevantAttributesToCapture.Add(DamageExecutionStatics().HealthDef);
}

void UCDamageExecutionCalculation::Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams,
                                                         FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
	const FGameplayEffectSpec& Spec = ExecutionParams.GetOwningSpec();
	const FGameplayTagContainer* SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
	const FGameplayTagContainer* TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();

	FAggregatorEvaluateParameters EvaluationParameters;
	EvaluationParameters.SourceTags = SourceTags;
	EvaluationParameters.TargetTags = TargetTags;

	// 1. 无敌状态检测 (Target 拥有 Invincible Tag 时，免伤直接跳过结算)
	if (TargetTags && TargetTags->HasTag(CTags::Abilities::State::Invincible))
	{
		return;
	}

	// 2. 捕获 Target 防御力
	float TargetDefense = 0.0f;
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageExecutionStatics().DefenseDef, EvaluationParameters, TargetDefense);
	TargetDefense = FMath::Max<float>(TargetDefense, 0.0f);

	// 3. 从 Spec 的 SetByCaller 中提取动态注入的数值
	// BaseDamage: 招式基础动作值
	float BaseDamage = Spec.GetSetByCallerMagnitude(CTags::Data::Damage::Base, false, -1.0f);
	if (BaseDamage < 0.0f)
	{
		// 容错兜底：若未通过 Tag 传入，则尝试读取默认或 10 点
		BaseDamage = 10.0f;
	}

	// ChargeMultiplier: 蓄力倍率（普攻默认为 1.0f）
	float ChargeMultiplier = Spec.GetSetByCallerMagnitude(CTags::Data::Damage::ChargeMultiplier, false, 1.0f);
	ChargeMultiplier = FMath::Max(ChargeMultiplier, 0.1f);

	// 4. 统一伤害计算公式
	// 护甲减伤公式：实际受击比率 = 100 / (100 + 防御力)
	const float DefenseFactor = 100.0f / (100.0f + TargetDefense);
	float CalculatedDamage = BaseDamage * ChargeMultiplier * DefenseFactor;

	// 保底伤害为 1 点
	CalculatedDamage = FMath::Max(CalculatedDamage, 1.0f);

	// 5. 将计算出的伤害通过 Additive -CalculatedDamage 输出扣除目标 Health
	OutExecutionOutput.AddOutputModifier(
		FGameplayModifierEvaluatedData(UCBaseAttributeSet::GetHealthAttribute(), EGameplayModOp::Additive, -CalculatedDamage)
	);
}
