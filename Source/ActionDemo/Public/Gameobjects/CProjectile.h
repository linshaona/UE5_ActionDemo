// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Gameobjects/CRemoteDamageActor.h"
#include "CProjectile.generated.h"

class UCapsuleComponent;
class UProjectileMovementComponent;
class UStaticMeshComponent;
class UNiagaraComponent;

/**
 * 通用弹道投射物 (Generic Projectile，移植自 GASBase ACProjectile)
 *
 * 判定管线（注入自举/过滤/结算/去重/命中广播/撞墙销毁/生命周期）全部继承
 * ACRemoteDamageActor 基类；本类只保留弹体的"形态"：
 * 1. UCapsuleComponent 胶囊碰撞 + UProjectileMovementComponent 直线飞行，朝向跟随速度。
 * 2. Overlap/Hit 事件绑定后把候选喂给基类管线（命中策略默认 SingleHit）。
 */
UCLASS()
class ACTIONDEMO_API ACProjectile : public ACRemoteDamageActor
{
	GENERATED_BODY()

public:
	ACProjectile();

	/**
	 * 兼容旧调用入口：转发基类 InitializeRemoteDamage（存量 GA/Notify/BP 调用不变）
	 * @param InParams 伤害参数包（包含发起者、伤害值、削韧、受击硬直等）
	 */
	UFUNCTION(BlueprintCallable, Category = "Projectile|Damage")
	void InitializeProjectile(const FCDamageEffectParams& InParams) { InitializeRemoteDamage(InParams); }

	/** 获取胶囊碰撞组件 */
	FORCEINLINE UCapsuleComponent* GetCollisionCapsule() const { return CollisionCapsule; }

	/** 获取飞行组件（速度/重力等弹道参数在蓝图直接调整它） */
	FORCEINLINE UProjectileMovementComponent* GetProjectileMovement() const { return ProjectileMovement; }

protected:
	virtual void BeginPlay() override;
	virtual UPrimitiveComponent* GetDamagePrimitive() const override;

	/** 触碰目标：命中角色/动态物体 → 喂基类判定管线（结算+单发销毁） */
	UFUNCTION()
	virtual void OnCapsuleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	                                   UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
	                                   bool bFromSweep, const FHitResult& SweepResult);

	/** 撞击阻挡：命中墙体/地面等静态几何体 → 基类撞墙销毁（播命中表现） */
	UFUNCTION()
	virtual void OnCapsuleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
	                          UPrimitiveComponent* OtherComp, FVector NormalImpulse,
	                          const FHitResult& Hit);

protected:
	// -------------------------------------------------------------
	// 核心组件配置
	// -------------------------------------------------------------
	/** 胶囊碰撞体（RootComponent；默认半高=半径即球形等价，BP 可调 CapsuleHalfHeight 拉长弹体受击区） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCapsuleComponent> CollisionCapsule;

	/** 飞行动力学组件 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	/** 弹体网格（可选外观，默认无网格，蓝图中配置） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> ProjectileMesh;

	/** 弹道拖尾特效组件（可选，默认无系统，蓝图中配置） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNiagaraComponent> TrailNiagaraComponent;
};
