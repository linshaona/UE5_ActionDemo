// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Gameobjects/CExplosiveProjectile.h"
#include "Engine/NetSerialization.h"
#include "CWaitStrikeProjectile.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;
class USoundBase;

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

/**
 * WaitStrike 悬停锁定突击弹体（ACExplosiveProjectile 的形态特化子类）
 *
 * 从共享爆炸弹基类解耦出的专属形态：类即形态，无引信策略选择，基类保留命中/定距双引信。
 * 流程：生成点直线飞向 WaitPointDistance 等待点 → 悬停 HoverDuration 蓄力（瞬转向最近可伤
 * 目标做"锁人"预兆，纯演出）→ 起飞瞬间经 CollectViableTargets 随机锁定一个可伤目标、其位置
 * StrikeScatterRadius 内水平均匀散布取落点 → StrikeSpeedMin/Max 区间随机速度直线突击 →
 * 抵达落点空爆（无有效目标沿当前朝向直飞 FallbackStrikeDistance 兜底）。
 * 悬停期触碰有效目标/撞墙仍提前引爆（基类 Overlap/Hit 处理器原样继承，引爆走基类爆风收集）。
 */
UCLASS()
class ACTIONDEMO_API ACWaitStrikeProjectile : public ACExplosiveProjectile
{
	GENERATED_BODY()

public:
	ACWaitStrikeProjectile();

	virtual void Tick(float DeltaTime) override;

protected:
	/** 进入新飞行阶段：服务器本地立即应用速度切换，Phase+StrikeVelocity 复制后客户端 OnRep 镜像 */
	void SetWaitStrikePhase(EWaitStrikePhase NewPhase);

	/** 起飞锁定：随机选一个可伤目标、其位置散布半径内水平取落点、突击速度区间内随机抽取（服务器） */
	void LaunchStrike();

	/** 各端阶段切换的本地执行（速度清零/套突击速度）——服务器切换与客户端 OnRep 共用 */
	void ApplyWaitStrikePhase();

	/** 悬停开始时朝最近可伤目标瞬转向（纯演出糖，不起锁定作用——落点起飞瞬间才定） */
	void FaceNearestViableTarget();

	/** Phase/StrikeVelocity 复制（与基类爆炸表现复制并存） */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Phase/StrikeVelocity 到达客户端后的镜像执行 */
	UFUNCTION()
	void OnRep_WaitStrikePhase();

public:
	// -------------------------------------------------------------
	// WaitStrike 配置（BP 资产默认值配置；直出通知模式的数据源）
	// -------------------------------------------------------------
	/** 生成点→等待点距离 (cm)，沿发射方向直线飞行 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaitStrike")
	float WaitPointDistance = 500.0f;

	/** 等待点悬停时长 (秒)，纯演出/蓄力段——落点在起飞瞬间才锁定 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaitStrike")
	float HoverDuration = 1.0f;

	/** 突击速度下限 (cm/s)，起飞瞬间在区间内随机抽取（防背板节奏） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaitStrike")
	float StrikeSpeedMin = 2200.0f;

	/** 突击速度上限 (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaitStrike")
	float StrikeSpeedMax = 3000.0f;

	/** 落点散布半径 (cm)，在锁定目标位置周围水平面内均匀随机取点——多发弹落点互不相同 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaitStrike")
	float StrikeScatterRadius = 200.0f;

	/** 起飞瞬间无有效目标时沿当前朝向直飞该距离后空爆（不空转不卡死） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaitStrike")
	float FallbackStrikeDistance = 800.0f;

	/** 悬停蓄力期挂载激活的粒子组件（进入 Hovering 激活，进入 Striking 关闭；蓝图中直接赋特效资产） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNiagaraComponent> HoverNiagaraComponent;

	/** 悬停结束、锁定突击起飞瞬间在悬停点播放的点火爆发特效（可选） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaitStrike|VFX")
	TObjectPtr<UNiagaraSystem> StrikeLaunchVFX = nullptr;

	/** 锁定突击起飞瞬间音效（可选） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaitStrike|SFX")
	TObjectPtr<USoundBase> StrikeLaunchSound = nullptr;

protected:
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
