// make by linshao

#include "AbilitySystem/Abilities/Enemy/CEnemyRangedAttack.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Character/CBaseEnemyCharacter.h"
#include "Damage/CCombatDamageLibrary.h"
#include "Gameobjects/CProjectile.h"
#include "GameplayTags/Tags.h"

UCEnemyRangedAttack::UCEnemyRangedAttack()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	// 默认监听投射物生成事件 Tag
	SpawnEventTag = CTags::Event::Combat::SpawnProjectile;

	// 攻击激活期间赋予角色 Attacking 状态标签
	ActivationOwnedTags.AddTag(CTags::Action::State::Attacking);
}

void UCEnemyRangedAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                         const FGameplayAbilityActorInfo* ActorInfo,
                                         const FGameplayAbilityActivationInfo ActivationInfo,
                                         const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	// 1. Cast 为敌人基类并校验提交
	ACBaseEnemyCharacter* EnemyCharacter = Cast<ACBaseEnemyCharacter>(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr);
	if (!EnemyCharacter || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 2. 无蒙太奇配置时：提交后立即生成投射物并结束（白盒测试路径，无需蒙太奇资产）
	if (!AttackMontage)
	{
		OnSpawnProjectile(FGameplayEventData());
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	// 3. 监听投射物生成事件 (由 UCSpawnProjectileNotify 触发)
	WaitSpawnEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this,
		SpawnEventTag,
		nullptr,
		false, // OnlyTriggerOnce: false 允许同一次技能中连发多枚投射物
		false  // OnlyMatchExact: false
	);
	if (WaitSpawnEventTask)
	{
		WaitSpawnEventTask->EventReceived.AddDynamic(this, &ThisClass::OnSpawnEventReceived);
		WaitSpawnEventTask->ReadyForActivation();
	}

	// 4. 播放攻击蒙太奇
	MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this,
		NAME_None,
		AttackMontage,
		1.0f
	);

	if (!MontageTask)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnMontageCompleted);
	MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnMontageInterrupted);
	MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnMontageCancelled);
	MontageTask->OnBlendOut.AddDynamic(this, &ThisClass::OnMontageBlendOut);

	MontageTask->ReadyForActivation();
}

void UCEnemyRangedAttack::OnSpawnEventReceived(FGameplayEventData Payload)
{
	OnSpawnProjectile(Payload);
}

void UCEnemyRangedAttack::OnSpawnProjectile_Implementation(const FGameplayEventData& Payload)
{
	ACBaseEnemyCharacter* EnemyCharacter = Cast<ACBaseEnemyCharacter>(GetAvatarActorFromActorInfo());
	if (!EnemyCharacter || !EnemyCharacter->HasAuthority() || !ProjectileClass) return;

	UWorld* World = GetWorld();
	if (!World) return;

	// 计算发射点 Transform（共享 helper：插槽优先取插座位置与朝向，否则角色位置+偏移）
	// 注意：统一后插槽存在时朝向取插座朝向（原实现仅取插座位置、朝向恒为角色朝向）——
	// 若 GA 资产配置了朝向偏斜的插槽，弹体初向以插座为准（更符合枪口语义）
	FVector SpawnLocation;
	FRotator SpawnRotation;
	UCCombatDamageLibrary::CalcWeaponSpawnTransform(EnemyCharacter, SpawnSocketName, SpawnOffset,
	                                                SpawnLocation, SpawnRotation);

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = EnemyCharacter;
	SpawnParams.Instigator = EnemyCharacter;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ACProjectile* Projectile = World->SpawnActor<ACProjectile>(ProjectileClass, SpawnLocation, SpawnRotation, SpawnParams);
	if (!Projectile) return;

	// 组装通用伤害参数包，弹道命中由 ACProjectile 走 UCCombatDamageLibrary 统一结算
	FCDamageEffectParams DamageParams;
	DamageParams.SourceActor = EnemyCharacter;
	DamageParams.BaseDamage = BaseDamage;
	DamageParams.ChargeMultiplier = 1.0f;
	DamageParams.PoiseDamage = PoiseDamage;
	DamageParams.HitStopDuration = HitStopDuration;
	DamageParams.HitReaction = HitReactionLevel;
	DamageParams.KnockupTier = KnockupTier;
	DamageParams.DamageEffectClass = DamageEffectClass;
	Projectile->InitializeProjectile(DamageParams);
}

	FCDamageEffectParams UCEnemyRangedAttack::GetRemoteDamageParams() const
{
	// 直出通知（UCSpawnRemoteDamageNotify）反查注入用：与 OnSpawnProjectile 的组包同源
	FCDamageEffectParams Params;
	Params.SourceActor = GetAvatarActorFromActorInfo();
	Params.BaseDamage = BaseDamage;
	Params.ChargeMultiplier = 1.0f;
	Params.PoiseDamage = PoiseDamage;
	Params.HitStopDuration = HitStopDuration;
	Params.HitReaction = HitReactionLevel;
	Params.KnockupTier = KnockupTier;
	Params.DamageEffectClass = DamageEffectClass;
	return Params;
}

int32 UCEnemyRangedAttack::GetRemoteSpawnCount_Implementation() const
{
	// 未配置（Min<1）= 不覆盖，通知用自身静态 SpawnCount；配置了则每次触发随机抽区间。
	// 战况升级（如血量阶段 3→5）在 GA 蓝图重写 GetRemoteSpawnCount 事件实现
	if (SpawnCountMin < 1)
	{
		return -1;
	}
	return FMath::RandRange(SpawnCountMin, FMath::Max(SpawnCountMin, SpawnCountMax));
}

void UCEnemyRangedAttack::EndAbility(const FGameplayAbilitySpecHandle Handle,
                                    const FGameplayAbilityActorInfo* ActorInfo,
                                    const FGameplayAbilityActivationInfo ActivationInfo,
                                    bool bReplicateEndAbility,
                                    bool bWasCancelled)
{
	if (WaitSpawnEventTask)
	{
		WaitSpawnEventTask->EndTask();
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UCEnemyRangedAttack::OnMontageCompleted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UCEnemyRangedAttack::OnMontageInterrupted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UCEnemyRangedAttack::OnMontageCancelled()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UCEnemyRangedAttack::OnMontageBlendOut()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
