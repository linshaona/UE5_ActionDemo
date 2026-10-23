// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Gameobjects/CRemoteDamageActor.h"
#include "CConeWaveActor.generated.h"

class USceneComponent;
class UNiagaraComponent;

/**
 * 圆锥推进波实体 (Advancing Cone Damage Wave)
 *
 * 形态 = 以生成点为锥顶、沿前向逐渐张开的圆锥判定区，随时间前向推进（冲击波推进模式）：
 * 波前（大端截面）从锥顶出发越推越远，判定半径随推进距离线性增长（ConeSpreadRate 斜率）——
 * 近窄远宽，Boss 身前发出的"锥形冲击"扫过的整体区域构成一个圆锥。
 *
 * 判定实现（查询驱动，同 ACShockwaveActor::AdvanceWave 模式）：
 * 每帧权威端以外接球收集 ECC_Pawn 候选 → 锥内精确测试（轴向窗 / 径向锥半径 / 高度窗 /
 * 遮挡射线"波不穿墙"）→ 基类统一管线（忽略源/存活/阵营/去重）→ 结算与全端命中表现。
 * 无物理碰撞体（同冲击波：Root=SceneComponent 纯逻辑锚点）；
 * 撞墙销毁走锥轴前瞻射线（推进方向被静态几何挡住即消散）。
 *
 * 与既有形态的分工：
 * - ACShockwaveActor：球半径原地径向扩散（地面环形波前）；
 * - 本类：锥形判定区推进（半径随推进距离张开，近窄远宽）。
 */
UCLASS()
class ACTIONDEMO_API ACConeWaveActor : public ACRemoteDamageActor
{
	GENERATED_BODY()

public:
	ACConeWaveActor();

	/** 兼容入口：转发基类 InitializeRemoteDamage（GA/Notify 注入参数包） */
	UFUNCTION(BlueprintCallable, Category = "ConeWave|Init")
	void InitializeConeWave(const FCDamageEffectParams& InParams) { InitializeRemoteDamage(InParams); }

	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	/** 无物理碰撞体形态（判定走查询；撞墙走锥轴线检测） */
	virtual UPrimitiveComponent* GetDamagePrimitive() const override { return nullptr; }

	/** 锥内精确测试（轴向窗 + 径向锥半径 + 高度窗 + 遮挡） */
	bool IsTargetInsideCone(AActor* Target) const;

	/** 遮挡：锥顶→目标射线被静态几何挡住免伤（波不穿墙） */
	bool IsOccluded(AActor* Target) const;

	/** 撞墙：锥轴前瞻射线（推进方向被静态几何挡住返回 true 并填 OutHit → 销毁消散） */
	bool IsWallBlocked(FHitResult& OutHit) const;

	/** 指定轴向距离处的锥判定半径（ConeStartRadius + 斜率·距离，封顶 ConeMaxRadius） */
	float ConeRadiusAt(float AxialDistance) const;

	/** 每帧判定收集与结算（仅权威端） */
	void CollectAndSettleTargets();

	/** 表现驱动（Niagara 半径参数/参考半径缩放；服务器 Tick / 客户端 OnRep 双入口共用） */
	void UpdateWaveVisuals();

	/** 锥形 Debug 轮廓（大端圆环 + 侧边线） */
	void DrawConeDebug();

	/** 半径复制落地：各端本地驱动表现 */
	UFUNCTION()
	void OnRep_CurrentRadius();

protected:
	// -------------------------------------------------------------
	// 组件
	// -------------------------------------------------------------
	/** 纯逻辑锚点（同 ACShockwaveActor：无碰撞体，判定/撞墙全走查询） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	/** 波体特效组件（可选，BP 配置资产；半径参数由 UpdateWaveVisuals 驱动） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNiagaraComponent> WaveNiagaraComponent;

	// -------------------------------------------------------------
	// 推进配置（冲击波式：v += a·dt 封顶；BP 资产默认值配置）
	// -------------------------------------------------------------
	/** 推进初速 (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ConeWave|Advance")
	float InitialSpeed = 600.0f;

	/** 推进加速度 (cm/s²) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ConeWave|Advance")
	float AdvanceAcceleration = 2400.0f;

	/** 推进速度上限 (cm/s，<=0 不封顶) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ConeWave|Advance")
	float MaxSpeed = 1800.0f;

	/** 最大推进距离 (cm，累计到顶即消散) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ConeWave|Advance")
	float MaxTravelDistance = 800.0f;

	// -------------------------------------------------------------
	// 锥形配置
	// -------------------------------------------------------------
	/** 锥顶起始半径 (cm，生成点处的判定半径) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ConeWave|Shape")
	float ConeStartRadius = 40.0f;

	/** 锥张开斜率：判定半径 / 推进距离（0.25 = 每推进 100cm 半径 +25cm；0 = 等径圆柱） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ConeWave|Shape")
	float ConeSpreadRate = 0.25f;

	/** 锥半径上限 (cm，<=0 不封顶) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ConeWave|Shape")
	float ConeMaxRadius = 150.0f;

	/** 高度窗半高 (cm)：目标相对锥顶 |ΔZ| 超出免伤（锥为水平张开、垂直截断；跳太高躲过波头） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ConeWave|Shape")
	float WaveHalfHeight = 200.0f;

	/** 遮挡检测通道（锥顶→目标射线；被挡目标免伤） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ConeWave|Shape")
	TEnumAsByte<ECollisionChannel> OcclusionChannel = ECC_Visibility;

	// -------------------------------------------------------------
	// 表现（复制驱动）
	// -------------------------------------------------------------
	/** 波体 Niagara 半径参数名（None 则不驱动；NS 内建同名 User 浮点参数控制波前宽度） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ConeWave|VFX")
	FName WaveRadiusParameter = FName("User.WaveRadius");

	/** 特效参考半径：>0 时按 (当前半径/参考半径) 均匀缩放特效组件（适配按固定尺寸制作的 NS） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ConeWave|VFX")
	float VFXReferenceRadius = 0.0f;

	/** 当前锥大端半径（服务器随推进增长，复制到各端驱动表现；起点=ConeStartRadius） */
	UPROPERTY(ReplicatedUsing = OnRep_CurrentRadius, BlueprintReadOnly, Category = "ConeWave|Shape")
	float CurrentRadius = 0.0f;

	// -------------------------------------------------------------
	// Debug
	// -------------------------------------------------------------
	/** 是否绘制实时锥形 Debug（自身开启 或 ACDebugActor 统一开启） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ConeWave|Debug")
	bool bDrawDebug = true;

	/** Debug 线颜色 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ConeWave|Debug", meta = (EditCondition = "bDrawDebug", EditConditionHides))
	FColor DebugColor = FColor(255, 215, 0, 255);

	/** Debug 线保留时长 (秒) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ConeWave|Debug", meta = (EditCondition = "bDrawDebug", EditConditionHides))
	float DebugDrawDuration = 0.05f;

private:
	/** 当前推进速度 */
	float CurrentSpeed = 0.0f;

	/** 累计推进距离 */
	float TraveledDistance = 0.0f;

	/** 锥顶（生成时刻位置，之后只平移不旋转） */
	FVector ConeOrigin = FVector::ZeroVector;

	/** 锥轴前向（生成时刻朝向） */
	FVector ConeForward = FVector::ForwardVector;
};
