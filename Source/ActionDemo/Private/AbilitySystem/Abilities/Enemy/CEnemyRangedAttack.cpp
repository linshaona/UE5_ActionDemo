// make by linshao

#include "AbilitySystem/Abilities/Enemy/CEnemyRangedAttack.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Character/CBaseEnemyCharacter.h"
#include "Components/SkeletalMeshComponent.h"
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

	// 计算发射点 Transform（插槽优先，其次角色位置+偏移；朝向沿角色前向）
	FVector SpawnLocation;
	FRotator SpawnRotation = EnemyCharacter->GetActorRotation();
	USkeletalMeshComponent* MeshComp = EnemyCharacter->GetMesh();
	if (MeshComp && !SpawnSocketName.IsNone() && MeshComp->DoesSocketExist(SpawnSocketName))
	{
		SpawnLocation = MeshComp->GetSocketLocation(SpawnSocketName);
	}
	else
	{
		const FVector Forward = EnemyCharacter->GetActorForwardVector();
		const FVector Right = EnemyCharacter->GetActorRightVector();
		const FVector Up = EnemyCharacter->GetActorUpVector();
		SpawnLocation = EnemyCharacter->GetActorLocation()
			+ Forward * SpawnOffset.X
			+ Right * SpawnOffset.Y
			+ Up * SpawnOffset.Z;
	}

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
