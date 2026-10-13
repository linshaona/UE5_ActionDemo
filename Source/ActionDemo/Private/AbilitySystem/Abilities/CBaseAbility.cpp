// make by linshao


#include "AbilitySystem/Abilities/CBaseAbility.h"

#include "AIController.h"
#include "AbilitySystemComponent.h"
#include "GameplayAbilities/Private/Tests/GameplayCueTests.h"
#include "Utils/UCustomDefinition.h"
#include "Components/CCombatComponent.h"
#include "GameplayTags/Tags.h"
#include "Network/CGameState.h"

namespace
{
	/** Boss 入场 CG 阶段判定（演出期环境冻结：拒绝敌我非死亡技能激活；伤害侧同闸见 CanDamage） */
	bool IsBossIntroPhase(const FGameplayAbilityActorInfo* ActorInfo)
	{
		const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
		const UWorld* World = Avatar ? Avatar->GetWorld() : nullptr;
		const ACGameState* MatchGS = World ? World->GetGameState<ACGameState>() : nullptr;
		return MatchGS && MatchGS->GetMatchPhase() == EMatchPhase::BossIntro;
	}
}

UCBaseAbility::UCBaseAbility()
{
	SetAssetTags(FGameplayTagContainer(CTags::Abilities::ActivateOnGiven));
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	ReplicationPolicy = EGameplayAbilityReplicationPolicy::ReplicateYes;

	// 死亡状态下禁止一切技能激活：死亡后角色保留鼠标视角（死亡镜头），不再整体 DisableInput，
	// 残留输入触发的技能（普攻/闪避/冲刺/跳跃等）统一由 Status.Dead 在此阻断
	ActivationBlockedTags.AddTag(CTags::Status::Dead);

	// 击飞状态下同样阻断一切技能激活（击飞+起身全程，标签由 GE_KnockdownState 在击飞时授予）。
	// 与死亡同理由：仅靠容器不可靠——BP 子类会整体覆盖本容器，硬闸见 CanActivateAbility
	ActivationBlockedTags.AddTag(CTags::Abilities::State::Knockdown);
}

bool UCBaseAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	// 死亡/击飞双硬闸（CanActivateAbility 层兜底）：蓝图子类编辑 ActivationBlockedTags 会整体覆盖
	// 构造函数默认值，把 Status.Dead 冲掉（GA_HeavyAttack/GA_Jump/GA_AirAttack/GA_NormalAttack_C_*
	// 曾因此死亡后仍可激活）。此处不再依赖容器数据，死亡/击飞期间直接拒绝一切激活。
	// 死亡技能自身豁免（UCDead 构造函数把资产标签设为 Status.Dead，据此识别）：
	// - Status.Dead 闸：GA_Dead 触发时标签尚未添加本就放行，显式豁免不再依赖时序巧合
	//   （ServerInitiated 镜像激活与 Dead 标签复制到客户端存在竞态窗口）
	// - Knockdown 闸：击飞中打死（无敌窗口外的滞空受击致死）时技能锁 tag 仍在，GA_Dead 被
	//   拦则死亡逻辑整体失效（卡击飞态、无布娃娃、复活异常）
	// - BossIntro 闸：入场 CG 演出期拒绝敌我非死亡技能（环境冻结；GA_Dead 同样豁免）
	if (ActorInfo && ActorInfo->AbilitySystemComponent.IsValid()
		&& !GetAssetTags().HasTagExact(CTags::Status::Dead)
		&& (ActorInfo->AbilitySystemComponent->HasMatchingGameplayTag(CTags::Status::Dead)
			|| ActorInfo->AbilitySystemComponent->HasMatchingGameplayTag(CTags::Abilities::State::Knockdown)
			|| ActorInfo->AbilitySystemComponent->HasMatchingGameplayTag(CTags::Status::AwaitBattle)
			|| IsBossIntroPhase(ActorInfo)))
	{
		return false;
	}

	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

void UCBaseAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (ActorInfo && ActorInfo->AvatarActor.IsValid())
	{
		AActor* Avatar = ActorInfo->AvatarActor.Get();
		if (UCCombatComponent* CombatComp = Avatar->FindComponentByClass<UCCombatComponent>())
		{
			CombatComp->ResetWeaponTraceState();
			CombatComp->ClearPreInput();
		}

		if (UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get())
		{
			ASC->RemoveGameplayCue(CTags::GameplayCue::Combat::WeaponTrail);
		}
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

