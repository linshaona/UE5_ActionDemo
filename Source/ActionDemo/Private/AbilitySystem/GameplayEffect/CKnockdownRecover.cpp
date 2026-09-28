// make by linshao

#include "AbilitySystem/GameplayEffect/CKnockdownRecover.h"

#include "AbilitySystem/CBaseAttributeSet.h"
#include "GameplayTags/Tags.h"

UCKnockdownRecover::UCKnockdownRecover(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// 瞬时修正：不占时长、不授 tag；数值由 GA 经 SetByCaller 注入
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FSetByCallerFloat SetByCaller;
	SetByCaller.DataTag = CTags::Data::Poise::Recover;

	FGameplayModifierInfo PoiseModifier;
	PoiseModifier.Attribute = UCBaseAttributeSet::GetPoiseAttribute();
	PoiseModifier.ModifierOp = EGameplayModOp::Additive;
	PoiseModifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);

	Modifiers.Add(PoiseModifier);
}
