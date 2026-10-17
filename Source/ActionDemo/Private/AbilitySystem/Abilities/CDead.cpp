// make by linshao

#include "AbilitySystem/Abilities/CDead.h"
#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffectTypes.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Character/CBaseCharacter.h"
#include "GameplayTags/Tags.h"

UCDead::UCDead()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	// 死亡由服务器权威触发（属性集结算后派发事件激活）。不能用 LocalPredicted：
	// 服务器侧直接激活不会镜像到 Owning Client。ServerInitiated 让状态逻辑
	// （Status.Dead 标签、打断、禁输入）自动镜像到 Owner 客户端。
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerInitiated;

	// 赋予 Dead 状态标签
	FGameplayTagContainer Tags;
	Tags.AddTag(CTags::Status::Dead);
	SetAssetTags(Tags);

	// 死亡时打断正在进行的动作
	CancelAbilitiesWithTag.AddTag(CTags::Action::State::Attacking);
	CancelAbilitiesWithTag.AddTag(CTags::Action::State::WaveAttacking);
	CancelAbilitiesWithTag.AddTag(CTags::Action::State::HeavyAttacking);
	CancelAbilitiesWithTag.AddTag(CTags::Action::State::Dodging);
	CancelAbilitiesWithTag.AddTag(CTags::Action::State::Sprinting);

	// 封锁后续输入与技能触发
	BlockAbilitiesWithTag.AddTag(CTags::Action::State::Attacking);
	BlockAbilitiesWithTag.AddTag(CTags::Action::State::WaveAttacking);
	BlockAbilitiesWithTag.AddTag(CTags::Action::State::HeavyAttacking);
	BlockAbilitiesWithTag.AddTag(CTags::Action::State::Dodging);
	BlockAbilitiesWithTag.AddTag(CTags::Action::State::Sprinting);

	// 击飞中打死豁免：从容器移除 Knockdown（基类构造函数加入）。击飞滞空期间被打死时锁 tag
	// 仍在，DoesAbilitySatisfyTagRequirements 会拦住本技能 → 死亡卡死；基类 CanActivateAbility
	// 的同名硬闸由资产标签 Status.Dead 豁免（见该处注释）。Status.Dead 保留：GA_Dead 触发时
	// 该标签尚未添加，不影响首次激活；复活重生由 ResetForRespawn 移除后自然解锁
	ActivationBlockedTags.RemoveTag(CTags::Abilities::State::Knockdown);

	// 通过 GameplayEvent 激活：属性集在服务端血量归零时派发 Event.Combat.Dead，
	// TriggerEventData 携带致死伤害量(EventMagnitude)，用于区分普通/大击杀死亡表现
	FAbilityTriggerData DeathTrigger;
	DeathTrigger.TriggerTag = CTags::Event::Combat::Dead;
	DeathTrigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(DeathTrigger);
}

void UCDead::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	/* [DEATH-DBG] 临时诊断：确认 GA_Dead 在哪些端被激活 + 死亡前 AnimInstance 状态（定位蒙太奇被冻问题）
	AActor* DbgAvatar = GetAvatarActorFromActorInfo();
	UE_LOG(LogTemp, Display, TEXT("[DEATH-DBG] GA_Dead Activate world=%s avatar=%s HasAuthority=%d"),
		DbgAvatar && DbgAvatar->GetWorld() ? *DbgAvatar->GetWorld()->GetName() : TEXT("NoWorld"),
		*GetNameSafe(DbgAvatar),
		DbgAvatar ? static_cast<int32>(DbgAvatar->HasAuthority()) : -1);

	if (const ACharacter* DbgChar = Cast<ACharacter>(DbgAvatar))
	{
		const USkeletalMeshComponent* DbgMesh = DbgChar->GetMesh();
		if (const UAnimInstance* DbgInst = DbgMesh ? DbgMesh->GetAnimInstance() : nullptr)
		{
			UE_LOG(LogTemp, Display, TEXT("[DEATH-DBG] prior-montage=%s anyBefore=%d meshTick=%d"),
				*GetNameSafe(DbgInst->GetCurrentActiveMontage()),
				DbgInst->IsAnyMontagePlaying() ? 1 : 0,
				DbgMesh && DbgMesh->IsComponentTickEnabled() ? 1 : 0);
		}
	}
	*/

	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	AActor* Avatar = GetAvatarActorFromActorInfo();
	// UE_LOG(LogTemp, Display, TEXT("[REV-DBG][%s] GA_Dead activated, avatar=%s"),
	// 	Avatar && Avatar->HasAuthority() ? TEXT("Server") : TEXT("Client"),
	// 	*GetNameSafe(Avatar));
	if (ASC)
	{
		// Dead 标签只由服务端添加并显式复制：loose tag 默认(TagRepState=None)不复制，而 ServerInitiated
		// 会在客户端镜像激活本能力，若客户端也本地加一份，ResetForRespawn 只清服务端，客户端计数
		// 永久残留 → 重生后所有技能被 UCBaseAbility::CanActivateAbility 的死亡硬闸拦死
		if (Avatar && Avatar->HasAuthority())
		{
			ASC->AddLooseGameplayTag(CTags::Status::Dead, 1, EGameplayTagReplicationState::TagAndCountToAll);
		}

		// 取消除本死亡技能外的所有执行中的技能
		ASC->CancelAllAbilities(this);
	}

	// 1. 禁用输入与移动组件
	DisableCharacterInput();

	// 2. 仅服务器派发死亡表现 GameplayCue：全端（服务器/Owning Client/模拟代理）各自本地执行蒙太奇与布娃娃
	//    RawMagnitude 编码死亡类型：0=普通死亡, >=1=大击杀死亡；NormalizedMagnitude>0 表示蒙太奇结束后进布娃娃
	if (ASC && Avatar && Avatar->HasAuthority())
	{
		// 大击杀结论由 UCBaseAttributeSet::TryTriggerDeath 判定（致死伤害阈值 或 重击及以上等级致死）
		// 并经事件 EventMagnitude 携带：>=1 为大击杀死亡
		const bool bLargeDeath = TriggerEventData && TriggerEventData->EventMagnitude >= 1.0f;

		AActor* KillerActor = nullptr;
		if (TriggerEventData)
		{
			KillerActor = const_cast<AActor*>(TriggerEventData->Instigator.Get());
		}

		FGameplayCueParameters CueParams;
		CueParams.Instigator = KillerActor;
		CueParams.EffectCauser = KillerActor;
		CueParams.Location = Avatar->GetActorLocation();
		CueParams.RawMagnitude = bLargeDeath ? 1.0f : 0.0f;
		CueParams.NormalizedMagnitude = bEnableRagdollOnDeath ? 1.0f : 0.0f;

		// 死亡表现按角色类型路由（玩家用父标签 GC_Death，敌人/Boss 走各自子标签），与受击/击飞/倒地同模式
		FGameplayTag DeathCueTag = CTags::GameplayCue::Combat::Dead;
		if (const ACBaseCharacter* DeadCharacter = Cast<ACBaseCharacter>(Avatar))
		{
			if (DeadCharacter->GetDeathCueTag().IsValid())
			{
				DeathCueTag = DeadCharacter->GetDeathCueTag();
			}
		}
		// [DEATH-DBG] 临时诊断
		UE_LOG(LogTemp, Display, TEXT("[DEATH-DBG] GA_Dead dispatch: avatar=%s cue=%s Large=%d Ragdoll=%d"),
			*GetNameSafe(Avatar), *DeathCueTag.ToString(), bLargeDeath ? 1 : 0, bEnableRagdollOnDeath ? 1 : 0);
		ASC->ExecuteGameplayCue(DeathCueTag, CueParams);
	}

	// 逻辑到此结束，表现完全交给 GameplayCue
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

void UCDead::DisableCharacterInput()
{
	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (!Character) return;

	// 输入处理：玩家本体不再整体 DisableInput——死亡后保留鼠标视角（死亡镜头）。
	// 移动由下方 MOVE_None 锁死；技能激活由 UCBaseAbility 的 ActivationBlockedTags(Status.Dead) 阻断；
	// 锁定/切目标在 ACPlayerCharacter 内按存活状态拦截。AI 仍直接停止移动。
	if (AController* Controller = Character->GetController())
	{
		if (Cast<APlayerController>(Controller) == nullptr)
		{
			Controller->StopMovement();
		}
	}

	// 禁用移动组件
	// 注意：不能 SetComponentTickEnabled(false)。远端受控角色（监听服务器上的客户端 pawn）的
	// Mesh 被引擎标记为 bOnlyAllowAutonomousTickPose，其动画只在 CharacterMovement 的
	// TickCharacterPose 中推进；停掉 CMC 会导致该端所有蒙太奇/动画永久冻结（如死亡表现）。
	// DisableMovement 进入 MOVE_None 已足以锁死位移。
	if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
	{
		MoveComp->StopMovementImmediately();
		MoveComp->DisableMovement();
	}
}

void UCDead::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
