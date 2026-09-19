// make by linshao


#include "AbilitySystem/CBaseAttributeSet.h"

#include "Abilities/GameplayAbilityTypes.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameplayEffectExtension.h"
#include "GameplayTags/Tags.h"
#include "Net/UnrealNetwork.h"
#include "Damage/CDamageTypes.h"

void UCBaseAttributeSet::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, Defense, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, bAttributesInitialized, COND_None, REPNOTIFY_Always);
}

void UCBaseAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	// Health 截断到 [0, MaxHealth]：MaxHealth 尚未初始化（=0）时不做上限截断，避免初始化顺序把血量清零
	if (Attribute == GetHealthAttribute())
	{
		const float EffectiveMax = (GetMaxHealth() > 0.0f) ? GetMaxHealth() : NewValue;
		NewValue = FMath::Clamp(NewValue, 0.0f, EffectiveMax);
	}
}

void UCBaseAttributeSet::PostGameplayEffectExecute(const struct FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);
	
		
	if (!bAttributesInitialized)
	{
		bAttributesInitialized = true;
		OnAttributeSetInitialized.Broadcast();
	}

	// 血量变化：钳制非负，并在服务端做权威死亡判定
	if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		if (GetHealth() < 0.0f)
		{
			SetHealth(0.0f);
		}

		if (GetHealth() <= 0.0f)
		{
			TryTriggerDeath(Data);
		}
	}
}

void UCBaseAttributeSet::TryTriggerDeath(const struct FGameplayEffectModCallbackData& Data) const
{
	AActor* OwnerActor = GetOwningActor();
	UAbilitySystemComponent* ASC = OwnerActor ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor) : nullptr;

	// 已处于死亡状态则不重复派发（GA_Dead 激活时会立即赋予 Status.Dead 标签）
	if (!ASC || ASC->HasMatchingGameplayTag(CTags::Status::Dead)) return;

	FGameplayEventData Payload;
	Payload.EventTag = CTags::Event::Combat::Dead;
	Payload.Instigator = Data.EffectSpec.GetEffectContext().GetInstigator();
	Payload.Target = ASC->GetAvatarActor();

	// 大击杀死亡判定（二选一即成立），结论经 EventMagnitude 携带：>=1 为大击杀死亡
	// - 致死伤害量达到 CLargeDeathDamageThreshold (CDamageTypes.h)；
	// - 致死一击的受击等级为 Heavy 及以上（能触发 LargeHit 的攻击，与受击表现同源判定，
	//   等级由 ApplyDamageEffect 经 SetByCaller(Data.Damage.HitReaction) 注入伤害 Spec）
	const float LethalDamage = FMath::Max(-Data.EvaluatedData.Magnitude, 0.0f);
	const float HitLevel = Data.EffectSpec.GetSetByCallerMagnitude(CTags::Data::Damage::HitReaction, false, 0.0f);
	const bool bLargeDeath = LethalDamage >= CLargeDeathDamageThreshold
		|| HitLevel >= static_cast<float>(EHitReactionLevel::Heavy);
	Payload.EventMagnitude = bLargeDeath ? 1.0f : 0.0f;

	Payload.ContextHandle = Data.EffectSpec.GetEffectContext();

	ASC->HandleGameplayEvent(CTags::Event::Combat::Dead, &Payload);
}

void UCBaseAttributeSet::OnRep_AttributesInitialized()
{
	if (bAttributesInitialized)
	{
		OnAttributeSetInitialized.Broadcast();
	}
}

void UCBaseAttributeSet::OnRep_Health(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass,Health,OldValue);
}

void UCBaseAttributeSet::OnRep_MaxHealth(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass,MaxHealth,OldValue);
}

void UCBaseAttributeSet::OnRep_Defense(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass,Defense,OldValue);
}
