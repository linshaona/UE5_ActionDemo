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
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, Poise, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, MaxPoise, COND_None, REPNOTIFY_Always);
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
	// Poise 截断到 [0, MaxPoise]（削韧累加不得为负或溢出上限）：MaxPoise 尚未初始化（=0）时不做上限截断，避免初始化顺序把累加值清零
	else if (Attribute == GetPoiseAttribute())
	{
		const float EffectiveMax = (GetMaxPoise() > 0.0f) ? GetMaxPoise() : NewValue;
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

	// 血量变化：钳制非负（含 BaseValue 收口），并在服务端做权威死亡判定
	if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		// BaseValue 收口：Instant GE（喝药回血等）直接改 Base——满血喝药的溢出量会"存进银行"
		//（Base=Max+溢出，显示被 PreAttributeChange 钳满）→ 之后第一次受伤 GE 先吃银行=白挨一打。
		// 必须无条件走 SetHealth（attribute setter 同步写回 Base+Current）：这里的 GetHealth() 读的
		// 是已被 PreAttributeChange 钳过的 CurrentValue 快照（100>100 恒 false），条件判断永远不成立，
		// 只有 setter 写回才能清掉 Base 里的存款——与 UCPlayerAttributeSet::SetMana 收口同款
		const float EffectiveMax = (GetMaxHealth() > 0.0f) ? GetMaxHealth() : GetHealth();
		SetHealth(FMath::Clamp(GetHealth(), 0.0f, EffectiveMax));

		if (GetHealth() <= 0.0f)
		{
			TryTriggerDeath(Data);
		}
	}
	// 韧性变化：钳制到 [0, MaxPoise]（GE 削韧累加不得打成负数或溢出上限），饱和时做服务端破韧判定
	else if (Data.EvaluatedData.Attribute == GetPoiseAttribute())
	{
		const float EffectiveMax = (GetMaxPoise() > 0.0f) ? GetMaxPoise() : GetPoise();
		SetPoise(FMath::Clamp(GetPoise(), 0.0f, EffectiveMax));

		TryTriggerPoiseBreak(Data);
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

void UCBaseAttributeSet::TryTriggerPoiseBreak(const struct FGameplayEffectModCallbackData& Data) const
{
	// [POISE-DBG] 入口追踪：每次韧性属性修改都打点（含数值与方向）
	if (GEngine)
	{
		UE_LOG(LogTemp, Warning, TEXT("[POISE-DBG] TryTriggerPoiseBreak [%s]: incoming=%f poise=%f max=%f health=%f"),
			*GetNameSafe(GetOwningActor()), Data.EvaluatedData.Magnitude, GetPoise(), GetMaxPoise(), GetHealth());
	}

	// 韧性系统未启用（MaxPoise 未配置）或削韧尚未累加至 MaxPoise：不触发
	if (GetMaxPoise() <= 0.0f || GetPoise() < GetMaxPoise())
	{
		// [POISE-DBG] 未饱和提前退出打点（只在正向累加时打，避免破韧清零噪声）
		if (Data.EvaluatedData.Magnitude > 0.0f && GEngine)
		{
			UE_LOG(LogTemp, Warning, TEXT("[POISE-DBG] [%s] not saturated: poise=%f < max=%f -> no break"),
				*GetNameSafe(GetOwningActor()), GetPoise(), GetMaxPoise());
		}
		return;
	}

	// 只对「本次结算实际累加」触发：排除破韧清零（-MaxPoise）等负向修改
	if (Data.EvaluatedData.Magnitude <= 0.0f)
	{
		return;
	}

	AActor* OwnerActor = GetOwningActor();
	UAbilitySystemComponent* ASC = OwnerActor ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor) : nullptr;
	if (!ASC)
	{
		return;
	}

	// 致死一击不破韧：死亡流程（GA_Dead）优先接管；GetHealth 判定兜底 Status.Dead 标签的添加时序
	if (GetHealth() <= 0.0f || ASC->HasMatchingGameplayTag(CTags::Status::Dead))
	{
		return;
	}

	// 已在击飞/倒地锁中不重复派发：破韧瞬间已清零、锁内削韧被 ExecCalc 跳过，累加值恒低于 Max，
	// 兜底防止锁期间饱和累积导致的重复广播（击飞有独立的位移表现与起身流程，不能被倒地打断）
	if (ASC->HasMatchingGameplayTag(CTags::Abilities::State::Knockdown))
	{
		return;
	}

	FGameplayEventData Payload;
	Payload.EventTag = CTags::Event::Combat::PoiseBreak;
	Payload.Instigator = Data.EffectSpec.GetEffectContext().GetInstigator();
	Payload.Target = ASC->GetAvatarActor();
	Payload.ContextHandle = Data.EffectSpec.GetEffectContext();

	// [POISE-DBG] 事件派发成功打点
	if (GEngine)
	{
		UE_LOG(LogTemp, Warning, TEXT("[POISE-DBG] [%s] PoiseBreak event DISPATCHED (instigator=%s)"),
			*GetNameSafe(GetOwningActor()), *GetNameSafe(Data.EffectSpec.GetEffectContext().GetInstigator()));
	}

	ASC->HandleGameplayEvent(CTags::Event::Combat::PoiseBreak, &Payload);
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

void UCBaseAttributeSet::OnRep_Poise(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass,Poise,OldValue);
}

void UCBaseAttributeSet::OnRep_MaxPoise(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass,MaxPoise,OldValue);
}
