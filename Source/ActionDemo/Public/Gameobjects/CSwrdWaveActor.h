// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Gameobjects/CRemoteDamageActor.h"
#include "Utils/UCustomDefinition.h"
#include "CSwrdWaveActor.generated.h"

class UBoxComponent;
class UProjectileMovementComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class USoundBase;
class UGameplayEffect;

/**
 * 剑气弹道实体 (Flying Crescent Sword Wave Projectile)
 *
 * 判定管线（注入/过滤/结算/去重/命中广播/生命周期）全部继承 ACRemoteDamageActor 基类；
 * 本类保留剑气的"形态"与"收益"：
 * 1. UBoxComponent 超宽扁平碰撞盒（贴合剑气月牙形状）+ UProjectileMovementComponent 零重力高速直线飞行。
 * 2. 内置穿透语义（HitPolicy=Piercing + MaxPierceCount 上限），单发剑气对每个敌人只结算一次伤害。
 * 3. 命中回能收益走基类 OnDamageSettled 钩子（EnergyRestoreGEClass/EnergyRestoreAmount 配置）。
 * 4. UNiagaraComponent 呈现刀光粒子特效；内置实时 Debug 轮廓绘制（bDrawDebug）。
 * 5. 行为对齐历史：不启用滞空受击区过滤（宽体穿波语义）、撞墙不播消散特效（bPlayFXOnBlocked=false）。
 */
UCLASS()
class ACTIONDEMO_API ACSwrdWaveActor : public ACRemoteDamageActor
{
	GENERATED_BODY()

public:
	ACSwrdWaveActor();

	virtual void Tick(float DeltaTime) override;

	/**
	 * 兼容旧调用入口：转发基类 InitializeRemoteDamage（存量 GA/Notify 调用不变）
	 * @param InParams 伤害参数包（包含发起者、伤害值、削韧、受击硬直等）
	 */
	UFUNCTION(BlueprintCallable, Category = "SwordWave|Damage")
	void InitializeSwordWave(const FCDamageEffectParams& InParams) { InitializeRemoteDamage(InParams); }

	/** 获取碰撞盒组件 */
	FORCEINLINE UBoxComponent* GetCollisionBox() const { return BoxComponent; }

	/** 获取飞行组件 */
	FORCEINLINE UProjectileMovementComponent* GetProjectileMovement() const { return ProjectileMovement; }

	/** 获取粒子特效组件 */
	FORCEINLINE UNiagaraComponent* GetNiagaraComponent() const { return NiagaraComponent; }

	// -------------------------------------------------------------
	// 能量回复配置与访问 (Hit-to-Restore Energy)
	// -------------------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "SwordWave|Energy")
	void SetEnergyRestoreGEClass(TSubclassOf<UGameplayEffect> InGEClass) { EnergyRestoreGEClass = InGEClass; }

	UFUNCTION(BlueprintPure, Category = "SwordWave|Energy")
	TSubclassOf<UGameplayEffect> GetEnergyRestoreGEClass() const { return EnergyRestoreGEClass; }

	UFUNCTION(BlueprintCallable, Category = "SwordWave|Energy")
	void SetEnergyRestoreAmount(float InAmount) { EnergyRestoreAmount = InAmount; }

	UFUNCTION(BlueprintPure, Category = "SwordWave|Energy")
	float GetEnergyRestoreAmount() const { return EnergyRestoreAmount; }

protected:
	virtual void BeginPlay() override;
	virtual UPrimitiveComponent* GetDamagePrimitive() const override;
	virtual void ModifyTargetParams(FCDamageEffectParams& Params, AActor* Target) override;

	/** 结算成功后的命中回能收益（能量回复 GE / 属性兜底）与命中点 Debug */
	virtual void OnDamageSettled(AActor* TargetActor, const FHitResult& HitResult) override;

	/** 碰撞重叠回调：喂基类判定管线（穿透策略在基类 HandlePostHit） */
	UFUNCTION()
	virtual void OnBoxOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	                          UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
	                          bool bFromSweep, const FHitResult& SweepResult);

	/** 碰撞阻挡回调（命中墙壁地面）：基类撞墙销毁 */
	UFUNCTION()
	virtual void OnHitBlock(UPrimitiveComponent* HitComponent, AActor* OtherActor,
	                        UPrimitiveComponent* OtherComp, FVector NormalImpulse,
	                        const FHitResult& Hit);

protected:
	// -------------------------------------------------------------
	// 核心组件配置
	// -------------------------------------------------------------
	/** 剑气碰撞盒（作为 RootComponent） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> BoxComponent;

	/** 剑气飞行动力学组件 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	/** 剑气特效组件 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNiagaraComponent> NiagaraComponent;

	// -------------------------------------------------------------
	// 弹道配置
	// -------------------------------------------------------------
	/** 碰撞检测通道 (默认与项目 ECC_Enemy 保持一致) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|Collision")
	TEnumAsByte<ECollisionChannel> CollisionChannel = ECC_Enemy;

	// -------------------------------------------------------------
	// 能量回复配置 (Hit-to-Restore Energy)
	// -------------------------------------------------------------
	/** 命中敌人时施加给发起者的能量回复 GE 类（如 GE_GainChargeEnergy） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|Energy")
	TSubclassOf<UGameplayEffect> EnergyRestoreGEClass = nullptr;

	/** 每次命中敌人回复的能量数值 (通过 SetByCaller: CTags::Data::Damage::Base 注入) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|Energy")
	float EnergyRestoreAmount = 15.0f;

	// -------------------------------------------------------------
	// 调试可视化 (Debug Visualizer)
	// -------------------------------------------------------------
	/** 是否开启实时 Debug 轮廓绘制 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|Debug")
	bool bDrawDebug = true;

	/** 实时 Debug 线框颜色 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|Debug", meta = (EditCondition = "bDrawDebug"))
	FColor DebugBoxColor = FColor(0, 255, 255, 255); // 青色 (Cyan)

	/** 命中点 Debug 球体颜色 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|Debug", meta = (EditCondition = "bDrawDebug"))
	FColor DebugHitColor = FColor::Red;

	/** 命中点 Debug 球体绘制时长 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|Debug", meta = (EditCondition = "bDrawDebug"))
	float DebugHitDuration = 1.0f;
};
