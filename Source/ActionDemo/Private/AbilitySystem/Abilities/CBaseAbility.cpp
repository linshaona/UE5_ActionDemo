// make by linshao


#include "AbilitySystem/Abilities/CBaseAbility.h"

#include "AIController.h"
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
