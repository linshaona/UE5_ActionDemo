// make by linshao

#include "Damage/CDamageExecutionCalculation.h"
#include "AbilitySystem/CBaseAttributeSet.h"
#include "GameplayTags/Tags.h"
#include "AbilitySystemComponent.h"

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

	UAbilitySystemComponent* TargetASC = ExecutionParams.GetTargetAbilitySystemComponent();
	UAbilitySystemComponent* SourceASC = ExecutionParams.GetSourceAbilitySystemComponent();

	FAggregatorEvaluateParameters EvaluationParameters;
	EvaluationParameters.SourceTags = SourceTags;
	EvaluationParameters.TargetTags = TargetTags;

	// 获取 Target 实时拥有的标签（LooseGameplayTags 不会被 Spec 快照捕获，必须查询 ASC 当前状态）
	FGameplayTagContainer TargetOwnedTags;
	if (TargetASC)
	{
		TargetASC->GetOwnedGameplayTags(TargetOwnedTags);
	}

	// 1. 完美闪避状态检测 (Target 处于 PerfectDodge 窗口时，触发完美闪避事件并免伤)
	if (TargetOwnedTags.HasTag(CTags::Abilities::State::PerfectDodge))
	{
		FGameplayEventData Payload;
		Payload.EventTag = CTags::Event::Combat::PerfectDodgeTriggered;
		Payload.Instigator = SourceASC ? SourceASC->GetAvatarActor() : nullptr;
		Payload.Target = TargetASC->GetAvatarActor();
		Payload.ContextHandle = Spec.GetContext();

		TargetASC->HandleGameplayEvent(CTags::Event::Combat::PerfectDodgeTriggered, &Payload);
		return;
	}

	// 2. 无敌状态检测 (Target 拥有 Invincible Tag 时，免伤直接跳过结算)
	if (TargetOwnedTags.HasTag(CTags::Abilities::State::Invincible))
	{
		return;
	}

	// 3. 捕获 Target 防御力
	float TargetDefense = 0.0f;
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageExecutionStatics().DefenseDef, EvaluationParameters, TargetDefense);
	TargetDefense = FMath::Max<float>(TargetDefense, 0.0f);

	// 4. 从 Spec 的 SetByCaller 中提取动态注入的数值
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

	// 5. 统一伤害计算公式
	// 护甲减伤公式：实际受击比率 = 100 / (100 + 防御力)
	const float DefenseFactor = 100.0f / (100.0f + TargetDefense);
	float CalculatedDamage = BaseDamage * ChargeMultiplier * DefenseFactor;

	// 保底伤害为 1 点
	CalculatedDamage = FMath::Max(CalculatedDamage, 1.0f);

	// 6. 将计算出的伤害通过 Additive -CalculatedDamage 输出扣除目标 Health
	OutExecutionOutput.AddOutputModifier(
		FGameplayModifierEvaluatedData(UCBaseAttributeSet::GetHealthAttribute(), EGameplayModOp::Additive, -CalculatedDamage)
	);

	// 7. 削韧：同一个 GE 同步累加目标韧性槽（SetByCaller.Data.Damage.Poise，攻击 GA 经伤害库注入正值）。
	// 语义为「从 0 累加到 MaxPoise 触发破韧」，UI 取反显示为满条削减的剩余韧性；缺省 0 = 本次不削韧
	// （未注入 Poise 的 GE 走此 ExecCalc 时不会误加）。倒地/击飞锁中不累加：破韧瞬间即清零、起身满条重来，
	// 倒地期间的输出对韧性是浪费的。受击方的 [0, MaxPoise] 钳制
	// 由 UCBaseAttributeSet::PreAttributeChange / PostGameplayEffectExecute 统一处理。
	// 完美闪避/无敌已在上方提前 return，均不会削韧
	const float PoiseDamage = Spec.GetSetByCallerMagnitude(CTags::Data::Damage::Poise, false, 0.0f);
	if (PoiseDamage != 0.0f && !TargetOwnedTags.HasTag(CTags::Abilities::State::Knockdown))
	{
		OutExecutionOutput.AddOutputModifier(
			FGameplayModifierEvaluatedData(UCBaseAttributeSet::GetPoiseAttribute(), EGameplayModOp::Additive, PoiseDamage)
		);
	}
}
