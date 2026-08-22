// make by linshao

#include "AbilitySystem/CPlayerAttributeSet.h"
#include "Net/UnrealNetwork.h"

void UCPlayerAttributeSet::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, ChargeEnergyGainRate, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, ChargeEnergy, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, MaxChargeEnergy, COND_None, REPNOTIFY_Always);
}

void UCPlayerAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	// 限制 ChargeEnergy 在 [0, MaxChargeEnergy] 之间
	// 增加对 MaxChargeEnergy <= 0 的保底，防止由于初始未赋值而被 0.0 锁死
	if (Attribute == GetChargeEnergyAttribute())
	{
		const float EffectiveMax = (GetMaxChargeEnergy() > 0.0f) ? GetMaxChargeEnergy() : 100.0f;
		NewValue = FMath::Clamp(NewValue, 0.0f, EffectiveMax);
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
