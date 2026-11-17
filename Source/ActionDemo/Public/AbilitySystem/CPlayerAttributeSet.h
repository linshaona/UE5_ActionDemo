// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "CBaseAttributeSet.h"
#include "Net/UnrealNetwork.h"
#include "CPlayerAttributeSet.generated.h"

/**
 *
 */
UCLASS()
class ACTIONDEMO_API UCPlayerAttributeSet : public UCBaseAttributeSet
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostGameplayEffectExecute(const struct FGameplayEffectModCallbackData& Data) override;

	// 蓄力能量自然增长速率（点/秒）
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Charge", ReplicatedUsing = OnRep_ChargeEnergyGainRate)
	FGameplayAttributeData ChargeEnergyGainRate;
	ATTRIBUTE_ACCESSORS(UCPlayerAttributeSet, ChargeEnergyGainRate);

	// 当前拥有的蓄力能量
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Charge", ReplicatedUsing = OnRep_ChargeEnergy)
	FGameplayAttributeData ChargeEnergy;
	ATTRIBUTE_ACCESSORS(UCPlayerAttributeSet, ChargeEnergy);

	// 最大蓄力能量上限
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Charge", ReplicatedUsing = OnRep_MaxChargeEnergy)
	FGameplayAttributeData MaxChargeEnergy;
	ATTRIBUTE_ACCESSORS(UCPlayerAttributeSet, MaxChargeEnergy);
	
	// 体力
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Charge", ReplicatedUsing = OnRep_Stamina)
	FGameplayAttributeData Stamina;
	ATTRIBUTE_ACCESSORS(UCPlayerAttributeSet, Stamina);
	
	// 最大体力
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Charge", ReplicatedUsing = OnRep_MaxStamina)
	FGameplayAttributeData MaxStamina;
	ATTRIBUTE_ACCESSORS(UCPlayerAttributeSet, MaxStamina);

	
	// 法力
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Charge", ReplicatedUsing = OnRep_Mana)
	FGameplayAttributeData Mana;
	ATTRIBUTE_ACCESSORS(UCPlayerAttributeSet, Mana);
	
	// 法力
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Charge", ReplicatedUsing = OnRep_MaxMana)
	FGameplayAttributeData MaxMana;
	ATTRIBUTE_ACCESSORS(UCPlayerAttributeSet, MaxMana);

	// 药瓶库存，初始数量由玩家的初始化 GE 设置。
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Potion", ReplicatedUsing = OnRep_HpPotionCount)
	FGameplayAttributeData HpPotionCount;
	ATTRIBUTE_ACCESSORS(UCPlayerAttributeSet, HpPotionCount);

	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Potion", ReplicatedUsing = OnRep_ManaPotionCount)
	FGameplayAttributeData ManaPotionCount;
	ATTRIBUTE_ACCESSORS(UCPlayerAttributeSet, ManaPotionCount);
	
	
	UFUNCTION()
	void OnRep_ChargeEnergyGainRate(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_ChargeEnergy(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxChargeEnergy(const FGameplayAttributeData& OldValue);
	
	UFUNCTION()
	void OnRep_Stamina(const FGameplayAttributeData& OldValue);
	
	UFUNCTION()
	void OnRep_MaxStamina(const FGameplayAttributeData& OldValue);
	
	UFUNCTION()
	void OnRep_Mana(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_MaxMana(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_HpPotionCount(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_ManaPotionCount(const FGameplayAttributeData& OldValue);
};
