// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Damage/CDamageTypes.h"
#include "CProjectile.generated.h"

class USphereComponent;
class UProjectileMovementComponent;
class UStaticMeshComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class USoundBase;

/**
 * 通用弹道投射物 (Generic Projectile，移植自 GASBase ACProjectile)
 *
 * 特性：
 * 1. USphereComponent 球形碰撞 + UProjectileMovementComponent 直线飞行，朝向跟随速度。
 * 2. 与 GAS 伤害框架（UCCombatDamageLibrary::ApplyDamageEffect）无缝集成，统一注入动作值、削韧与受击硬直。
 * 3. 阵营过滤：UCGameFunctionLibrary::CanDamage（协作不伤友军、PvP 仅跨队可伤）。
 * 4. 生命周期：命中有效目标即结算并销毁；撞墙(WorldStatic Block)销毁；超时(FlightLifeSpan)销毁。
 */
UCLASS()
class ACTIONDEMO_API ACProjectile : public AActor
{
	GENERATED_BODY()

public:
	ACProjectile();

	/**
	 * 初始化并注入投射物伤害参数（Spawn 后同帧调用；同时登记发起者并忽略其自身与附属 Actor）
	 * @param InParams 伤害参数包（包含发起者、伤害值、削韧、受击硬直等）
	 */
	UFUNCTION(BlueprintCallable, Category = "Projectile|Damage")
	void InitializeProjectile(const FCDamageEffectParams& InParams);

	/** 获取球形碰撞组件 */
	FORCEINLINE USphereComponent* GetCollisionSphere() const { return CollisionSphere; }

	/** 获取飞行组件（速度/重力等弹道参数在蓝图直接调整它） */
	FORCEINLINE UProjectileMovementComponent* GetProjectileMovement() const { return ProjectileMovement; }

protected:
	virtual void BeginPlay() override;

	/** 重叠进入：命中角色/动态物体（伤害结算入口） */
	UFUNCTION()
	virtual void OnSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	                                  UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
	                                  bool bFromSweep, const FHitResult& SweepResult);

	/** 撞击阻挡：命中墙体/地面等静态几何体（不结算伤害，播命中特效后销毁） */
	UFUNCTION()
	virtual void OnSphereHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
	                         UPrimitiveComponent* OtherComp, FVector NormalImpulse,
	                         const FHitResult& Hit);

	/** 对命中目标执行伤害结算与打击反馈，然后销毁自身 */
	virtual void ApplyDamageAndDestroy(AActor* TargetActor, const FHitResult& HitResult);

	/** 播放命中特效与音效（命中目标与撞墙共用） */
	virtual void PlayImpactFX(const FHitResult& HitResult);

protected:
	// -------------------------------------------------------------
	// 核心组件配置
	// -------------------------------------------------------------
	/** 球形碰撞体（作为 RootComponent） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> CollisionSphere;

	/** 飞行动力学组件 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	/** 弹体网格（可选外观，默认无网格，蓝图中配置） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> ProjectileMesh;

	/** 弹道拖尾特效组件（可选，默认无系统，蓝图中配置） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNiagaraComponent> TrailNiagaraComponent;

	// -------------------------------------------------------------
	// 弹道与生命周期配置
	// -------------------------------------------------------------
	/** 投射物存活最长时间 (秒，超时自动销毁；<=0 表示不设超时) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|Flight")
	float FlightLifeSpan = 3.0f;

	// -------------------------------------------------------------
	// 打击反馈与特效
	// -------------------------------------------------------------
	/** 命中时生成的粒子特效（可选） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|VFX")
	TObjectPtr<UNiagaraSystem> HitImpactVFX = nullptr;

	/** 命中时播放的音效（可选） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|SFX")
	TObjectPtr<USoundBase> HitImpactSound = nullptr;

protected:
	/** 伤害描述参数包（通过 InitializeProjectile 注入） */
	UPROPERTY(BlueprintReadOnly, Category = "Projectile|Damage")
	FCDamageEffectParams DamageEffectParams;
};
