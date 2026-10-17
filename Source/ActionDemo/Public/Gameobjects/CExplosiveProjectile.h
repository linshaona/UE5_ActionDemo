// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Gameobjects/CProjectile.h"
#include "Engine/NetSerialization.h"
#include "Net/UnrealNetwork.h"
#include "CExplosiveProjectile.generated.h"

class UNiagaraSystem;
class USoundBase;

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
	/** 飞到等待点悬停，起飞瞬间随机锁定一个可伤目标并在其周围散布取落点，区间随机速度直线突击至落点引爆 */
	WaitStrike     UMETA(DisplayName = "WaitStrike (悬停锁定突击)"),
};

/**
 * WaitStrike 飞行阶段（服务器 Tick 推进；Phase 与 StrikeVelocity 复制到客户端镜像驱动，保证各端弹道一致）
 */
UENUM(BlueprintType)
enum class EWaitStrikePhase : uint8
{
	/** 直线飞向等待点 */
	FlyToWaitPoint UMETA(DisplayName = "FlyToWaitPoint (飞向等待点)"),
	/** 等待点悬停蓄力（纯演出段，落点未定；起飞瞬间才锁定） */
	Hovering       UMETA(DisplayName = "Hovering (悬停蓄力)"),
	/** 直线突击飞向起飞瞬间锁定的落点 */
	Striking       UMETA(DisplayName = "Striking (突击)"),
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

	// -------------------------------------------------------------
	// WaitStrike 悬停锁定突击（三段状态机，服务器 Tick 驱动）
	// -------------------------------------------------------------

	/** 进入新飞行阶段：服务器本地立即应用速度切换，Phase+StrikeVelocity 复制后客户端 OnRep 镜像 */
	void SetWaitStrikePhase(EWaitStrikePhase NewPhase);

	/** 起飞锁定：随机选一个可伤目标、其位置散布半径内水平取落点、突击速度区间内随机抽取（服务器） */
	void LaunchStrike();

	/** 各端阶段切换的本地执行（速度清零/套突击速度）——服务器切换与客户端 OnRep 共用 */
	void ApplyWaitStrikePhase();

	/** 悬停开始时朝最近可伤目标瞬转向（纯演出糖，不起锁定作用——落点起飞瞬间才定） */
	void FaceNearestViableTarget();

	/** WaitStrike 复制状态同步（Phase 与突击速度向量到各端） */
	void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Phase/StrikeVelocity 到达客户端后的镜像执行 */
	UFUNCTION()
	void OnRep_WaitStrikePhase();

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

	/** 爆心整体爆炸音效（可选） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosive|SFX")
	TObjectPtr<USoundBase> ExplosionSound = nullptr;

	// -------------------------------------------------------------
	// WaitStrike 配置（BP 资产默认值配置；直出通知模式的数据源）
	// -------------------------------------------------------------
	/** WaitStrike：生成点→等待点距离 (cm)，沿发射方向直线飞行 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosive|WaitStrike",
		meta = (EditCondition = "FusePolicy == EExplosiveFuse::WaitStrike", EditConditionHides))
	float WaitPointDistance = 500.0f;

	/** WaitStrike：等待点悬停时长 (秒)，纯演出/蓄力段——落点在起飞瞬间才锁定 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosive|WaitStrike",
		meta = (EditCondition = "FusePolicy == EExplosiveFuse::WaitStrike", EditConditionHides))
	float HoverDuration = 1.0f;

	/** WaitStrike：突击速度下限 (cm/s)，起飞瞬间在区间内随机抽取（防背板节奏） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosive|WaitStrike",
		meta = (EditCondition = "FusePolicy == EExplosiveFuse::WaitStrike", EditConditionHides))
	float StrikeSpeedMin = 2200.0f;

	/** WaitStrike：突击速度上限 (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosive|WaitStrike",
		meta = (EditCondition = "FusePolicy == EExplosiveFuse::WaitStrike", EditConditionHides))
	float StrikeSpeedMax = 3000.0f;

	/** WaitStrike：落点散布半径 (cm)，在锁定目标位置周围水平面内均匀随机取点——多发弹落点互不相同 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosive|WaitStrike",
		meta = (EditCondition = "FusePolicy == EExplosiveFuse::WaitStrike", EditConditionHides))
	float StrikeScatterRadius = 200.0f;

	/** WaitStrike：起飞瞬间无有效目标时沿当前朝向直飞该距离后空爆（不空转不卡死） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosive|WaitStrike",
		meta = (EditCondition = "FusePolicy == EExplosiveFuse::WaitStrike", EditConditionHides))
	float FallbackStrikeDistance = 800.0f;

protected:
	/** 已引爆标记（防重复引爆：重叠帧内多目标/撞墙并发触发） */
	bool bDetonated = false;

	/** TravelDistance 引信的飞行起点（BeginPlay 记录，服务器侧使用） */
	FVector TravelStartLocation = FVector::ZeroVector;

	// -------------------------------------------------------------
	// WaitStrike 运行状态
	// -------------------------------------------------------------
	/** 当前飞行阶段（复制：客户端 OnRep 镜像速度切换） */
	UPROPERTY(ReplicatedUsing = OnRep_WaitStrikePhase)
	EWaitStrikePhase WaitStrikePhase = EWaitStrikePhase::FlyToWaitPoint;

	/** 突击速度向量（方向 × 起飞瞬间随机抽中的速度；复制后客户端直接套用保证弹道一致） */
	UPROPERTY(ReplicatedUsing = OnRep_WaitStrikePhase)
	FVector_NetQuantize100 StrikeVelocity;

	/** 悬停已积累时间（服务器） */
	float HoverElapsedTime = 0.0f;

	/** 突击起点（起飞瞬间记录；兜底直飞的距离基准） */
	FVector StrikeTravelStart = FVector::ZeroVector;

	/** 突击落点（起飞瞬间锁定；服务器私有，到达判定用） */
	FVector StrikeTargetLocation = FVector::ZeroVector;

	/** 是否锁定到有效落点（false = 无目标兜底直飞模式） */
	bool bHasStrikeTarget = false;
};
