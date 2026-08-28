// make by linshao


#include "AbilitySystem/Abilities/CBaseAbility.h"

#include "AIController.h"
#include "AbilitySystemComponent.h"
#include "GameplayAbilities/Private/Tests/GameplayCueTests.h"
#include "Utils/UCustomDefinition.h"

UCBaseAbility::UCBaseAbility()
{
	SetAssetTags(FGameplayTagContainer(CTags::Abilities::ActivateOnGiven));
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	ReplicationPolicy = EGameplayAbilityReplicationPolicy::ReplicateYes;

	// 死亡状态下禁止一切技能激活：死亡后角色保留鼠标视角（死亡镜头），不再整体 DisableInput，
	// 残留输入触发的技能（普攻/闪避/冲刺/跳跃等）统一由 Status.Dead 在此阻断
	ActivationBlockedTags.AddTag(CTags::Status::Dead);
}

bool UCBaseAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	// 死亡硬闸（CanActivateAbility 层兜底）：蓝图子类编辑 ActivationBlockedTags 会整体覆盖构造函数
	// 默认值，把 Status.Dead 冲掉（GA_HeavyAttack/GA_Jump/GA_AirAttack/GA_NormalAttack_C_* 曾因此
	// 死亡后仍可激活）。此处不再依赖容器数据，死亡期间直接拒绝一切激活。
	// GA_Dead 自身不受影响：它被触发时 Status.Dead 尚未添加（激活后才由 ActivateAbility 赋予），
	// 重生时由 ACPlayerState::ResetForRespawn 移除该标签解锁。
	if (ActorInfo && ActorInfo->AbilitySystemComponent.IsValid()
		&& ActorInfo->AbilitySystemComponent->HasMatchingGameplayTag(CTags::Status::Dead))
	{
		return false;
	}

	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}
