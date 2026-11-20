// make by linshao

#include "AbilitySystem/Abilities/Enemy/CEnemyRangedAttack.h"

#include "AIController.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Vector.h"
#include "Character/CBaseEnemyCharacter.h"
#include "Damage/CCombatDamageLibrary.h"
#include "Gameobjects/CProjectile.h"
#include "GameplayTags/Tags.h"

UCEnemyRangedAttack::UCEnemyRangedAttack()
{
	// 默认监听投射物生成事件 Tag
	SpawnEventTag = CTags::Event::Combat::SpawnProjectile;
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
	// 计算发射点 Transform（共享 helper：插槽优先取插座位置与朝向，否则角色位置+偏移）。
	// 注意：统一后插槽存在时朝向取插座朝向（原实现仅取插座位置、朝向恒为角色朝向）——
	// 若 GA 资产配置了朝向偏斜的插槽，弹体初向以插座为准（更符合枪口语义）
	FVector SpawnLocation;
	FRotator SpawnRotation;
	if (!ResolveSpawnTransform(SpawnLocation, SpawnRotation)) return;

	// 基类每次生成事件恒定 1 发（多发批量见子类 UCEnemyMultiShotAttack）
	SpawnSingleProjectile(SpawnLocation, SpawnRotation);
}

bool UCEnemyRangedAttack::ResolveSpawnTransform(FVector& OutLocation, FRotator& OutRotation)
{
	ACBaseEnemyCharacter* EnemyCharacter = Cast<ACBaseEnemyCharacter>(GetAvatarActorFromActorInfo());
	if (!EnemyCharacter || !EnemyCharacter->HasAuthority() || !ProjectileClass) return false;

	UCCombatDamageLibrary::CalcWeaponSpawnTransform(EnemyCharacter, SpawnSocketName, SpawnOffset,
	                                                OutLocation, OutRotation);

	// 瞄准点覆盖：BB 键有效时初向改指瞄准点（GAS 事件路径与多发子类共用本函数）
	if (FVector AimLocation; ResolveAimLocation(AimLocation))
	{
		const FVector Dir = AimLocation - OutLocation;
		if (!Dir.IsNearlyZero())
		{
			OutRotation = Dir.Rotation();
		}
	}
	return true;
}

bool UCEnemyRangedAttack::ResolveAimLocation(FVector& OutAimLocation) const
{
	if (!bAimAtBlackboardLocation || AimLocationKeyName == NAME_None) return false;

	const ACBaseEnemyCharacter* EnemyCharacter = Cast<ACBaseEnemyCharacter>(GetAvatarActorFromActorInfo());
	if (!EnemyCharacter) return false;

	const AAIController* AIController = Cast<AAIController>(EnemyCharacter->GetController());
	const UBlackboardComponent* Blackboard = AIController ? AIController->GetBlackboardComponent() : nullptr;
	if (!Blackboard) return false;

	const FBlackboard::FKey AimKey = Blackboard->GetKeyID(AimLocationKeyName);
	if (!Blackboard->GetLocationFromEntry(AimKey, OutAimLocation)) return false;

	// Actor 键在发射帧读取位置。仅 Vector 键沿用零向量作为无目标的约定。
	return !OutAimLocation.IsZero() || Blackboard->GetKeyType(AimKey) != UBlackboardKeyType_Vector::StaticClass();
}

ACProjectile* UCEnemyRangedAttack::SpawnSingleProjectile(const FVector& Location, const FRotator& Rotation)
{
	UWorld* World = GetWorld();
	ACBaseEnemyCharacter* EnemyCharacter = Cast<ACBaseEnemyCharacter>(GetAvatarActorFromActorInfo());
	if (!World || !EnemyCharacter || !ProjectileClass) return nullptr;

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = EnemyCharacter;
	SpawnParams.Instigator = EnemyCharacter;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ACProjectile* Projectile = World->SpawnActor<ACProjectile>(ProjectileClass, Location, Rotation, SpawnParams);
	if (!Projectile) return nullptr;

	// 组装通用伤害参数包，弹道命中由 ACProjectile 走 UCCombatDamageLibrary 统一结算
	Projectile->InitializeProjectile(GetRemoteDamageParams());
	return Projectile;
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

bool UCEnemyRangedAttack::GetRemoteAimLocation_Implementation(FVector& OutAimLocation) const
{
	// 直出通知反查入口：BB 瞄准键有效时返回 true，通知用 (瞄准点-生成点) 覆盖弹体初向
	return ResolveAimLocation(OutAimLocation);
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
