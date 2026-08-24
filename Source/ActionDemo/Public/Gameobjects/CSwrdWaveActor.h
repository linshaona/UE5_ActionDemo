// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Damage/CDamageTypes.h"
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
 * 特性：
 * 1. 采用 UProjectileMovementComponent 实现平滑高速直线飞行，支持零重力与初速度调节。
 * 2. 采用 UBoxComponent 作为超宽扁平碰撞盒（贴合剑气月牙形状），支持 Overlap 检测。
 * 3. 搭载 UNiagaraComponent 呈现高品质刀光粒子特效。
 * 4. 内置穿透判定（bIsPiercing）与多目标命中去重（HitActors），单发剑气对每个敌人只结算一次伤害。
 * 5. 与 GAS 伤害框架（UCCombatDamageLibrary）无缝集成，统一注入动作值、削韧与受击硬直。
 * 6. 内置实时 Debug 轮廓绘制（bDrawDebug），在飞行每一帧实时渲染剑气碰撞盒线框。
 */
UCLASS()
class ACTIONDEMO_API ACSwrdWaveActor : public AActor
{
	GENERATED_BODY()

public:
	ACSwrdWaveActor();

	virtual void Tick(float DeltaTime) override;

	/**
	 * 初始化并注入剑气伤害参数
	 * @param InParams 伤害参数包（包含发起者、伤害值、削韧、受击硬直等）
	 */
	UFUNCTION(BlueprintCallable, Category = "SwordWave|Damage")
	void InitializeSwordWave(const FCDamageEffectParams& InParams);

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

	/** 碰撞重叠回调 */
	UFUNCTION()
	virtual void OnBoxOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	                          UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
	                          bool bFromSweep, const FHitResult& SweepResult);

	/** 碰撞阻挡/阻挡碰撞回调（如命中墙壁地面） */
	UFUNCTION()
	virtual void OnHitBlock(UPrimitiveComponent* HitComponent, AActor* OtherActor,
	                        UPrimitiveComponent* OtherComp, FVector NormalImpulse,
	                        const FHitResult& Hit);

	/** 执行命中伤害结算与打击反馈 */

	virtual void ApplyDamageToTarget(AActor* TargetActor, const FHitResult& HitResult);

	/** 播放命中特效/音效并销毁 */
	virtual void ExplodeAndDestroy(const FHitResult& HitResult);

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
	// 弹道与穿透配置
	// -------------------------------------------------------------
	/** 是否支持穿透敌人（true = 穿过敌人继续飞行并造成伤害；false = 命中首个敌人即爆炸销毁） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|Flight")
	bool bIsPiercing = true;

	/** 最大穿透敌人数量限制（<= 0 表示无限穿透直至射程终点） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|Flight", meta = (EditCondition = "bIsPiercing"))
	int32 MaxPierceCount = 0;

	/** 剑气飞行存活最长时间 (秒) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|Flight")
	float FlightLifeSpan = 2.0f;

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
	// 打击反馈与特效
	// -------------------------------------------------------------
	/** 命中敌人时生成的粒子特效（可选） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|VFX")
	TObjectPtr<UNiagaraSystem> HitImpactVFX = nullptr;

	/** 命中敌人时播放的音效（可选） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|SFX")
	TObjectPtr<USoundBase> HitImpactSound = nullptr;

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

protected:
	/** 伤害描述参数包（通过 InitializeSwordWave 注入） */
	UPROPERTY(BlueprintReadOnly, Category = "SwordWave|Damage")
	FCDamageEffectParams DamageEffectParams;

	/** 本发剑气已经命中过的 Actor 列表（防止多帧重叠产生重复多重伤害） */
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> HitActors;

	/** 当前已穿透命中的敌人计数 */
	int32 CurrentPierceCount = 0;
};
