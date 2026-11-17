// make by linshao


#include "AbilitySystem/Abilities/CBaseAbility.h"

#include "AIController.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Abilities/CBasePoiseBreak.h"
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
		&& !GetAssetTags().HasTagExact(CTags::Status::Dead))
	{
		const bool bIsDodgeAbility = GetAssetTags().HasTagExact(CTags::Input::Dodge);
		const UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();

		// [POISE-DBG] 敌人攻击 GA 被闸时打点（限敌方 GA，避免玩家侧刷屏）
		if (ASC->HasMatchingGameplayTag(CTags::Abilities::State::Knockdown) && !bIsDodgeAbility)
		{
			static const FName EnemyAttackParent(TEXT("CTags.Abilities.Enemy"));
			const FGameplayTagContainer Owned = GetAssetTags();
			bool bEnemyAttack = false;
			for (const FGameplayTag& T : Owned)
			{
				if (T.ToString().StartsWith(EnemyAttackParent.ToString())) { bEnemyAttack = true; break; }
			}
			if (bEnemyAttack)
			{
				UE_LOG(LogTemp, Warning, TEXT("[POISE-DBG] [%s] enemy GA %s BLOCKED by knockdown lock"),
					*GetNameSafe(ActorInfo->AvatarActor.Get()), *GetName());
			}
		}

		if (ASC->HasMatchingGameplayTag(CTags::Status::Dead)
			|| ASC->HasMatchingGameplayTag(CTags::Abilities::State::Knockdown)
			|| ASC->HasMatchingGameplayTag(CTags::Status::AwaitBattle)
			|| IsBossIntroPhase(ActorInfo))
		{
			if (bIsDodgeAbility)
			{
				UE_LOG(LogTemp, Display, TEXT("[DODGE-DBG] CanActivateAbility FALSE: dead=%d kd=%d await=%d intro=%d"),
					ASC->HasMatchingGameplayTag(CTags::Status::Dead) ? 1 : 0,
					ASC->HasMatchingGameplayTag(CTags::Abilities::State::Knockdown) ? 1 : 0,
					ASC->HasMatchingGameplayTag(CTags::Status::AwaitBattle) ? 1 : 0,
					IsBossIntroPhase(ActorInfo) ? 1 : 0);
			}
			return false;
		}

		// 受击硬直闸门：持有 Action.State.HitReacting 期间禁止激活主动技能（避免连段被打断瞬间
		// 下一击立刻激活顶掉受击动作）；破韧倒地豁免（UCBasePoiseBreak 基类——玩家/敌人子类是
		// 兄弟关系，IsA 必须挂基类否则敌人子类漏豁免），且受击取消窗口
		// (Window.Cancel) 内仅放行闪避(Input.Dodge)取消受击后摇
		if (ASC->HasMatchingGameplayTag(CTags::Action::State::HitReacting) && !IsA<UCBasePoiseBreak>())
		{
			const bool bDodgeInCancelWindow = bIsDodgeAbility
				&& ASC->HasMatchingGameplayTag(CTags::Window::Cancel);
			if (!bDodgeInCancelWindow)
			{
				if (bIsDodgeAbility)
				{
					UE_LOG(LogTemp, Display, TEXT("[DODGE-DBG] CanActivateAbility FALSE: hitReact=%d winCancel=%d"),
						ASC->GetTagCount(CTags::Action::State::HitReacting),
						ASC->GetTagCount(CTags::Window::Cancel));
				}
				return false;
			}
		}
	}

	const bool bSuperAllow = Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
	if (!bSuperAllow && GetAssetTags().HasTagExact(CTags::Input::Dodge))
	{
		FString FailTagsStr;
		if (OptionalRelevantTags && !OptionalRelevantTags->IsEmpty())
		{
			FailTagsStr = OptionalRelevantTags->ToStringSimple();
		}
		const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
		UE_LOG(LogTemp, Display, TEXT("[DODGE-DBG] Super::CanActivateAbility FALSE: failTags=[%s] owned=[%s]"),
			*FailTagsStr, ASC ? *ASC->GetOwnedGameplayTags().ToStringSimple() : TEXT("null"));
	}
	return bSuperAllow;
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

