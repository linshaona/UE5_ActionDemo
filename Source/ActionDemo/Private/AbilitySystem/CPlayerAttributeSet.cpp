// make by linshao

#include "AbilitySystem/CPlayerAttributeSet.h"
#include "GameplayEffectExtension.h"
#include "Net/UnrealNetwork.h"

void UCPlayerAttributeSet::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, ChargeEnergyGainRate, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, ChargeEnergy, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, MaxChargeEnergy, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, Stamina, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, MaxStamina, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, Mana, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, MaxMana, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, HpPotionCount, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, ManaPotionCount, COND_None, REPNOTIFY_Always);
}

void UCPlayerAttributeSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);

	if (Attribute == GetHpPotionCountAttribute() || Attribute == GetManaPotionCountAttribute())
	{
		NewValue = FMath::Max(0.0f, FMath::RoundToFloat(NewValue));
	}
}

void UCPlayerAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	// 限制 ChargeEnergy 在 [0, MaxChargeEnergy] 之间
	if (Attribute == GetChargeEnergyAttribute())
	{
		const float EffectiveMax = (GetMaxChargeEnergy() > 0.0f) ? GetMaxChargeEnergy() : 100.0f;
		NewValue = FMath::Clamp(NewValue, 0.0f, EffectiveMax);
	}
	// 限制 Stamina 在 [0, MaxStamina] 之间
	else if (Attribute == GetStaminaAttribute())
	{
		const float EffectiveMax = (GetMaxStamina() > 0.0f) ? GetMaxStamina() : 100.0f;
		NewValue = FMath::Clamp(NewValue, 0.0f, EffectiveMax);
	}
	// 限制 Mana 在 [0, MaxMana] 之间（喝药回蓝等 GE 不得溢出上限；MaxMana 未初始化时不截上限，避免把初始化值压到回退值）
	else if (Attribute == GetManaAttribute())
	{
		const float EffectiveMax = (GetMaxMana() > 0.0f) ? GetMaxMana() : NewValue;
		NewValue = FMath::Clamp(NewValue, 0.0f, EffectiveMax);
	}
}

void UCPlayerAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	// Mana 收口（含 BaseValue）：Instant GE（喝药回蓝等）无论 ModifierOp 是 AddBase 还是 Additive
	// 都直接改 BaseValue——PreAttributeChange 只钳得住 CurrentValue 显示快照，Base 里的溢出量
	// 会"存进银行"：满蓝喝药 +30 → Base=80（显示钳 50）→ 之后扣蓝 GE 先吃银行（首招免蓝）。
	// 这里按官方模式对 Base 二次钳制，满蓝喝药的溢出量真正丢弃。
	// 注意：只拦截 GE 路径（本回调仅 GE 触发）；SetNumericAttributeBase 直改（Boss 血量缩放等）不经此处
	if (Data.EvaluatedData.Attribute == GetManaAttribute())
	{
		const float EffectiveMax = (GetMaxMana() > 0.0f) ? GetMaxMana() : 100.0f;
		SetMana(FMath::Clamp(GetMana(), 0.0f, EffectiveMax));
	}

	if (Data.EvaluatedData.Attribute == GetStaminaAttribute())
	{
		const float EffectiveMax = (GetMaxStamina() > 0.0f) ? GetMaxStamina() : 100.0f;
		SetStamina(FMath::Clamp(GetStamina(), 0.0f, EffectiveMax));
	}
	else if (Data.EvaluatedData.Attribute == GetChargeEnergyAttribute())
	{
		const float EffectiveMax = (GetMaxChargeEnergy() > 0.0f) ? GetMaxChargeEnergy() : 100.0f;
		SetChargeEnergy(FMath::Clamp(GetChargeEnergy(), 0.0f, EffectiveMax));
	}
}

void UCPlayerAttributeSet::OnRep_ChargeEnergyGainRate(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, ChargeEnergyGainRate, OldValue);
}

void UCPlayerAttributeSet::OnRep_ChargeEnergy(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, ChargeEnergy, OldValue);
}

void UCPlayerAttributeSet::OnRep_MaxChargeEnergy(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, MaxChargeEnergy, OldValue);
}

void UCPlayerAttributeSet::OnRep_Stamina(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, Stamina, OldValue);
}

void UCPlayerAttributeSet::OnRep_MaxStamina(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, MaxStamina, OldValue);
}

void UCPlayerAttributeSet::OnRep_Mana(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, Mana, OldValue);
}

void UCPlayerAttributeSet::OnRep_MaxMana(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, MaxMana, OldValue);
}

void UCPlayerAttributeSet::OnRep_HpPotionCount(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, HpPotionCount, OldValue);
}

void UCPlayerAttributeSet::OnRep_ManaPotionCount(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, ManaPotionCount, OldValue);
}
