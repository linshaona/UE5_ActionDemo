// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Gameobjects/CProjectile.h"
#include "Engine/NetSerialization.h"
#include "Net/UnrealNetwork.h"
#include "CExplosiveProjectile.generated.h"

class UNiagaraSystem;
class USoundBase;
class UCameraShakeBase;

/**
 * 爆炸弹体 (Explosive Projectile)：命中/定距双引信 + 爆心范围结算
 *
 * 在通用弹体（ACProjectile = 球形碰撞 + 直线飞行）之上叠加"引爆"语义：
 * 1. 引信策略 EExplosiveFuse：ImpactHit = 命中首个有效目标/撞墙即引爆（远程爆炸弹）；
 *    TravelDistance = 飞行固定距离后自动空爆（中距离范围炮）。两种引信碰到目标/墙都提前引爆。
 * 2. 引爆：爆心球形 Overlap 收集 BlastRadius 内目标，逐个过 ACRemoteDamageActor 统一判定管线
 *    （忽略源/存活/阵营/滞空受击区/去重）结算——触碰目标也经爆风收集，不双算。
 * 3. 可选距离降挡：水平距离超过 FullTierRadius 的目标击飞挡位降一档（沿用冲击波语义）。
 * 4. 爆炸表现：MulticastExplosionFX（NetMulticast+Reliable）全端播爆心整体特效音效；
 *    逐目标命中特效仍走基类 MulticastImpactFX。
 */
UENUM(BlueprintType)
enum class EExplosiveFuse : uint8
{
	/** 命中首个有效目标/撞墙即引爆 */
	ImpactHit      UMETA(DisplayName = "ImpactHit (命中引爆)"),
	/** 飞行固定距离后自动空爆（碰到目标/墙提前引爆） */
	TravelDistance UMETA(DisplayName = "TravelDistance (定距引爆)"),
};

UCLASS()
class ACTIONDEMO_API ACExplosiveProjectile : public ACProjectile
{
	GENERATED_BODY()

public:
	ACExplosiveProjectile();

	virtual void Tick(float DeltaTime) override;

protected:
	virtual void BeginPlay() override;

	/** 触碰目标：两种引信都提前引爆（不直接结算触碰者——统一进爆风收集，基类去重防双算） */
	virtual void OnCapsuleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	                                   UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
	                                   bool bFromSweep, const FHitResult& SweepResult) override;

	/** 撞墙：引爆（爆心整体表现替代单发命中特效） */
	virtual void OnCapsuleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
	                          UPrimitiveComponent* OtherComp, FVector NormalImpulse,
	                          const FHitResult& Hit) override;

	/** 结算前参数钩子：满挡半径外目标击飞挡位降一档 */
	virtual void ModifyTargetParams(FCDamageEffectParams& Params, AActor* Target) override;

	/** 引爆：范围收集 → 逐目标过基类管线 → 爆炸表现 → 销毁（幂等，仅权威端） */
	void Detonate(const FHitResult& HitResult);

	/** 爆心整体表现全端广播（服务器/单机本地立即执行，联机客户端同步爆炸点） */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastExplosionFX(FVector_NetQuantize ExplosionCenter);

	/** 本地爆炸表现执行（爆心整体特效音效；可选，逐目标命中特效走基类 HitImpactVFX） */
	virtual void PlayExplosionFX(const FVector& ExplosionCenter);

public:
	// -------------------------------------------------------------
	// 引信与爆炸配置（BP 资产默认值配置；直出通知模式的数据源）
	// -------------------------------------------------------------
	/** 引信策略：命中引爆 / 定距引爆 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosive|Fuse")
	EExplosiveFuse FusePolicy = EExplosiveFuse::ImpactHit;

	/** TravelDistance 引信：飞行距离达到即引爆 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosive|Fuse",
		meta = (EditCondition = "FusePolicy == EExplosiveFuse::TravelDistance", EditConditionHides))
	float DetonateDistance = 600.0f;

	/** 爆心伤害半径 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosive|Blast")
	float BlastRadius = 300.0f;

	/** 是否按爆心水平距离对击飞挡位降档（内圈满挡，外圈降一档） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosive|Blast")
	bool bDowngradeTierByDistance = true;

	/** 满挡半径（水平距离超过则击飞挡位降一档） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosive|Blast",
		meta = (EditCondition = "bDowngradeTierByDistance", EditConditionHides))
	float FullTierRadius = 150.0f;

	/** 爆心整体爆炸特效（可选；逐目标命中特效用基类 HitImpactVFX） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosive|VFX")
	TObjectPtr<UNiagaraSystem> ExplosionVFX = nullptr;

	/** 爆炸特效参考半径：>0 时按 (BlastRadius / ExplosionVFXReferenceRadius) 均匀缩放爆炸粒子 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosive|VFX")
	float ExplosionVFXReferenceRadius = 0.0f;

	/** 爆炸特效 Niagara 半径参数名（非 None 时向粒子系统写入 BlastRadius） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosive|VFX")
	FName ExplosionRadiusParameter = NAME_None;

	/** 爆心整体爆炸音效（可选） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosive|SFX")
	TObjectPtr<USoundBase> ExplosionSound = nullptr;

	/** 爆炸瞬间世界空间相机震动（按距离向周边玩家衰减，可选） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosive|Camera")
	TSubclassOf<UCameraShakeBase> ExplosionCameraShake = nullptr;

	/** 爆炸震屏外半径 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosive|Camera", meta = (ClampMin = "0.0"))
	float ExplosionShakeOuterRadius = 1500.0f;

	// -------------------------------------------------------------
	// 调试可视化（PIE 核对爆风结算范围）
	// -------------------------------------------------------------
	/** 是否在引爆点绘制爆风范围球形线框（半径=BlastRadius） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosive|Debug")
	bool bDrawBlastDebug = true;

	/** 爆风范围线框显示持续时间 (秒) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosive|Debug",
		meta = (EditCondition = "bDrawBlastDebug", EditConditionHides))
	float BlastDebugDrawDuration = 3.0f;

protected:
	/** 已引爆标记（防重复引爆：重叠帧内多目标/撞墙并发触发） */
	bool bDetonated = false;

	/** TravelDistance 引信的飞行起点（BeginPlay 记录，服务器侧使用） */
	FVector TravelStartLocation = FVector::ZeroVector;
};
