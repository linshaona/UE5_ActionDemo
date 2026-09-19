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
