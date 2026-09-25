// make by linshao


#include "AbilitySystem/GameplayEffect/CKnockdownState.h"

#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"
#include "GameplayTags/Tags.h"

UCKnockdownState::UCKnockdownState(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// 无限时长：解锁由起身蒙太奇末尾 UCNotify_KnockupRecover 触发 ClearKnockdownState 按句柄移除，
	// 死亡/复活边沿与 8s 超时 Timer 兜底（Instant 时长会让 tag 挂不上，TargetTags 组件也会告警）
	DurationPolicy = EGameplayEffectDurationType::Infinite;

	// UE5.5+ 组件化 GE：Granted Tags 由组件承载（InheritableOwnedTagsContainer 已废弃，
	// 写法照抄引擎 UGameplayEffect::ConvertTargetTagsComponent 的迁移路径）。
	// ⚠ 不能用 FindOrAddComponent/AddComponent：其对新建组件走空名 NewObject，在构造函数
	// 上下文触发 "NewObject with empty name" 致命断言（引擎自身这套迁移代码在
	// PostCDOCompiled/PostLoad 里跑所以没事）；构造函数内必须走 ObjectInitializer
	// 的 CreateDefaultSubobject，再手动挂进 GEComponents（参照引擎 PostCDOCompiledFixupSubobjects）
	UTargetTagsGameplayEffectComponent* TargetTagMods = ObjectInitializer.CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(this, TEXT("TargetTagMods"));
	FInheritedTagContainer TagMods;
	TagMods.AddTag(CTags::Abilities::State::Knockdown);
	TargetTagMods->SetAndApplyTargetTagChanges(TagMods);
	GEComponents.Add(TargetTagMods);
}
