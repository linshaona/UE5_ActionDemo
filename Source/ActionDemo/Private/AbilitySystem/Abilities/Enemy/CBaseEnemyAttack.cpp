// make by linshao

#include "AbilitySystem/Abilities/Enemy/CBaseEnemyAttack.h"

#include "AbilitySystemComponent.h"
#include "GameplayTags/Tags.h"

UCBaseEnemyAttack::UCBaseEnemyAttack()
{
	// 攻击激活期间授予角色 Attacking 状态标签
	//（原 UCEnemyNormalAttack / UCEnemyRangedAttack / UCSecondaryBlast 三处 ctor 重复逻辑上收）
	ActivationOwnedTags.AddTag(CTags::Action::State::Attacking);

	// 攻击互斥闸（容器层）：上一个攻击 GA 未结束（Attacking 仍在 ASC 上）时，
	// 本类全部子类 GA 的激活请求一律拒绝
	ActivationBlockedTags.AddTag(CTags::Action::State::Attacking);
}

bool UCBaseEnemyAttack::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                           const FGameplayAbilityActorInfo* ActorInfo,
                                           const FGameplayTagContainer* SourceTags,
                                           const FGameplayTagContainer* TargetTags,
                                           FGameplayTagContainer* OptionalRelevantTags) const
{
	// 攻击互斥硬闸（与 UCBaseAbility 的 Dead/Knockdown 硬闸同模式）：
	// ActivationBlockedTags 为 EditDefaultsOnly 属性，BP 子类一旦在编辑器里编辑过该容器，
	// 序列化值会整体覆盖 C++ ctor 默认值，容器层互斥即静默失效。此处直接判 ASC 的
	// Attacking 标签，与容器数据无关，任何 BP 子类都无法绕过。
	if (ActorInfo && ActorInfo->AbilitySystemComponent.IsValid()
		&& ActorInfo->AbilitySystemComponent->HasMatchingGameplayTag(CTags::Action::State::Attacking))
	{
		return false;
	}

	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}
