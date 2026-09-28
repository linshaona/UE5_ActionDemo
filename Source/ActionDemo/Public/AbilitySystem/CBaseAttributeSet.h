// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "CBaseAttributeSet.generated.h"

/**
 * 
 */

//属性初始化的宏
#define ATTRIBUTE_ACCESSORS(ClassName,PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName) 

//广播
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FAttributesInitialized);

UCLASS()
class ACTIONDEMO_API UCBaseAttributeSet : public UAttributeSet
{
	GENERATED_BODY()
	
public:
	//生命周期需要重写的函数
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;
	
	virtual void PostGameplayEffectExecute(const struct FGameplayEffectModCallbackData& Data) override;

	/** 数值截断：Health 不得溢出 [0, MaxHealth]（喝药回血等 GE 一律经过这里） */
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	
		
	UPROPERTY(BlueprintAssignable)
	FAttributesInitialized OnAttributeSetInitialized;
	
	UPROPERTY(ReplicatedUsing = OnRep_AttributesInitialized)
	bool bAttributesInitialized = false;
	
	UFUNCTION()
	void OnRep_AttributesInitialized();
	
	
	
	UPROPERTY(BlueprintReadOnly,ReplicatedUsing = OnRep_Health/*网络同步的回调函数*/)
	FGameplayAttributeData Health;
		
	UPROPERTY(BlueprintReadOnly,ReplicatedUsing = OnRep_MaxHealth/*网络同步的回调函数*/)
	FGameplayAttributeData MaxHealth;
	
	UPROPERTY(BlueprintReadOnly,ReplicatedUsing = OnRep_Defense/*网络同步的回调函数*/)
	FGameplayAttributeData Defense;

	// 韧性累加值：被攻击方削韧 GE 正向累加（SetByCaller.Data.Damage.Poise），累加至 MaxPoise 触发破韧倒地后清零；
	// UI 韧性条取反显示（MaxPoise - Poise），表现为「满条削减」的剩余韧性
	UPROPERTY(BlueprintReadOnly,ReplicatedUsing = OnRep_Poise/*网络同步的回调函数*/)
	FGameplayAttributeData Poise;

	// 韧性槽上限
	UPROPERTY(BlueprintReadOnly,ReplicatedUsing = OnRep_MaxPoise/*网络同步的回调函数*/)
	FGameplayAttributeData MaxPoise;
		
	
	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_Defense(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_Poise(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_MaxPoise(const FGameplayAttributeData& OldValue);
	
	ATTRIBUTE_ACCESSORS(ThisClass, Health);
	ATTRIBUTE_ACCESSORS(ThisClass, MaxHealth);
	ATTRIBUTE_ACCESSORS(ThisClass, Defense);
	ATTRIBUTE_ACCESSORS(ThisClass, Poise);
	ATTRIBUTE_ACCESSORS(ThisClass, MaxPoise);

private:
	/** 服务端死亡判定：血量归零时派发 Event.Combat.Dead（EventMagnitude 携带大击杀结论），由 GA_Dead 的 AbilityTriggers 激活 */
	void TryTriggerDeath(const struct FGameplayEffectModCallbackData& Data) const;

	/** 服务端破韧判定：削韧累加至 MaxPoise 时派发 Event.Combat.PoiseBreak，由 GA_PoiseBreak 的 AbilityTriggers 激活 */
	void TryTriggerPoiseBreak(const struct FGameplayEffectModCallbackData& Data) const;
};
