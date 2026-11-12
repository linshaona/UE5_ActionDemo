// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/Enemy/CBaseEnemyAttack.h"
#include "AbilitySystem/IRemoteDamageProvider.h"
#include "Damage/CDamageTypes.h"
#include "CEnemyRangedAttack.generated.h"

class UAnimMontage;
class UAbilityTask_PlayMontageAndWait;
class UAbilityTask_WaitGameplayEvent;
class UGameplayEffect;
class ACProjectile;

/**
 * 敌人远程攻击技能 (仿 UCEnemyNormalAttack，命中结算替换为生成投射物)
 *
 * 流程：激活 → 监听生成事件 → 播放攻击蒙太奇 →
 * 蒙太奇中的 UCSpawnProjectileNotify 关键帧触发 GameplayEvent → 生成 ACProjectile 弹道 →
 * 弹道命中由 ACProjectile 内部走 UCCombatDamageLibrary::ApplyDamageEffect 统一结算。
 *
 * 另实现 IRemoteDamageProvider：直出模式通知（UCSpawnRemoteDamageNotify）反查激活 GA 时
 * 经 GetRemoteDamageParams 取走本技能配置的伤害参数包，注入通知直接生成的弹体。
 *
 * 数量语义：基类每个生成事件恒定只出 1 发（GetRemoteSpawnCount 走接口默认 -1 = 不覆盖），
 * 不携带任何批量数量字段；"一次 N 发"的多发形态由子类 UCEnemyMultiShotAttack 承担。
 */
UCLASS()
class ACTIONDEMO_API UCEnemyRangedAttack : public UCBaseEnemyAttack, public IRemoteDamageProvider
{
	GENERATED_BODY()

public:
	UCEnemyRangedAttack();

	/** 直出通知反查入口：返回本 GA 配置的完整伤害参数包（SourceActor=Avatar） */
	virtual FCDamageEffectParams GetRemoteDamageParams() const override;

	/** 直出通知反查入口：BB 瞄准键有效时返回 true 并输出瞄准点（弹体初向改指该点） */
	virtual bool GetRemoteAimLocation_Implementation(FVector& OutAimLocation) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	                             const FGameplayAbilityActorInfo* ActorInfo,
	                             const FGameplayAbilityActivationInfo ActivationInfo,
	                             const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle,
	                        const FGameplayAbilityActorInfo* ActorInfo,
	                        const FGameplayAbilityActivationInfo ActivationInfo,
	                        bool bReplicateEndAbility,
	                        bool bWasCancelled) override;

protected:
	/** 接收来自 UCSpawnProjectileNotify 的生成事件 */
	UFUNCTION()
	void OnSpawnEventReceived(FGameplayEventData Payload);

	/** 生成投射物结算（可通过蓝图重写定制弹道逻辑） */
	UFUNCTION(BlueprintNativeEvent, Category = "Combat|Projectile")
	void OnSpawnProjectile(const FGameplayEventData& Payload);
	virtual void OnSpawnProjectile_Implementation(const FGameplayEventData& Payload);

protected:
	/** 解析发射点 Transform（插槽优先取插座位姿，否则角色位置+偏移）；无效（非权威/无弹类）返回 false。
	 *  bAimAtBlackboardLocation 开启且黑板键有效时，OutRotation 被覆盖为指向瞄准点的朝向 */
	bool ResolveSpawnTransform(FVector& OutLocation, FRotator& OutRotation);

	/** 解析本帧瞄准点：bAimAtBlackboardLocation 开启且施放者带 AIController 黑板时，
	 *  读 AimLocationKeyName 指定的 Vector 键（零向量视为未设置返回 false） */
	bool ResolveAimLocation(FVector& OutAimLocation) const;

	/** 以指定 Transform 生成单发弹体并注入伤害参数包（OnSpawnProjectile 的执行体，多发子类复用） */
	ACProjectile* SpawnSingleProjectile(const FVector& Location, const FRotator& Rotation);

	// 蒙太奇状态回调
	UFUNCTION()
	void OnMontageCompleted();

	UFUNCTION()
	void OnMontageInterrupted();

	UFUNCTION()
	void OnMontageCancelled();

	UFUNCTION()
	void OnMontageBlendOut();

public:
	/** 攻击播放的蒙太奇（内含 UCSpawnProjectileNotify 关键帧） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Anim")
	TObjectPtr<UAnimMontage> AttackMontage;

	/** 生成的投射物 Actor 类（需为 ACProjectile 或其子类） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Projectile")
	TSubclassOf<ACProjectile> ProjectileClass;

	/** 发射骨骼/武器插槽名称 (NAME_None 则用角色位置+偏移) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Projectile")
	FName SpawnSocketName = NAME_None;

	/** 发射点相对角色的世界偏移 (插槽不存在或未配置时生效) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Projectile")
	FVector SpawnOffset = FVector(60.0f, 0.0f, 50.0f);

	/** 瞄准点覆盖开关：开启时弹体初向 = (瞄准点 - 生成点)，覆盖插座/角色朝向的历史解析。
	 *  瞄准点从施放者 AIController 黑板的 Vector 键实时读取（BT/装饰器/任务在开火前写入，
	 *  典型键 = UpdateTargetInfo 服务维护的 TargetLocation，键名在 AimLocationKeyName 配置）；
	 *  键未设置/零向量时回退历史朝向 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Projectile", meta = (InlineEditor))
	bool bAimAtBlackboardLocation = false;

	/** 瞄准点黑板键名（bAimAtBlackboardLocation 开启时读取；须为 BB 中的 Vector 键） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Projectile", meta = (EditCondition = "bAimAtBlackboardLocation", EditConditionHides))
	FName AimLocationKeyName = "TargetLocation";

	/** 动作值基础伤害 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	float BaseDamage = 12.0f;

	/** 削韧破防值 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	float PoiseDamage = 8.0f;

	/** 攻击卡肉/顿帧时间 (秒) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	float HitStopDuration = 0.05f;

	/** 受击硬直等级 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	EHitReactionLevel HitReactionLevel = EHitReactionLevel::Light;

	/** 击飞强度挡位（仅受击等级为 KnockUp/BlowAway 时显示） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage", meta = (EditCondition = "HitReactionLevel == EHitReactionLevel::KnockUp || HitReactionLevel == EHitReactionLevel::BlowAway", EditConditionHides))
	EKnockupTier KnockupTier = EKnockupTier::Medium;

	/** 伤害结算应用的 GameplayEffect 类 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	/** 监听生成投射物的 Tag (默认 CTags::Event::Combat::SpawnProjectile) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Tags")
	FGameplayTag SpawnEventTag;

private:
	UPROPERTY()
	TObjectPtr<UAbilityTask_PlayMontageAndWait> MontageTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> WaitSpawnEventTask;
};
