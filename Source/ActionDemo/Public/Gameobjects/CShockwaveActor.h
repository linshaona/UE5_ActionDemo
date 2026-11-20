// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Damage/CDamageTypes.h"
#include "CShockwaveActor.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;
class UGameplayEffect;
class USoundBase;

/**
 * 爆炸波实体（Ground Shockwave：从爆心按"初速+加速度"向外扩散的地面环形波前）
 *
 * 生成方式：蒙太奇关键帧上的 UCSpawnShockwaveNotify 直接生成（服务端，复制到各端），
 * 全部参数（伤害 + 扩散 + 特效）配置在 BP_Shockwave 资产（本类子类）默认值上，
 * BeginPlay 自举（SourceActor 取 Instigator）——不依赖任何 GA。
 * InitializeShockwave 保留给需要运行时注入的调用方（注入后跳过自举）。
 *
 * 1. 半径推进：每帧 R += v·dt；v += a·dt；v = min(v, MaxSpeed)（MaxSpeed<=0 表示不封顶）
 * 2. 环带判定：每帧对球体 R_cur 做 ECC_Pawn Overlap，过滤出水平距离落在
 *    (R_prev, R_cur] 环带内的新目标——按距离过滤，天然免疫高速扩散的漏帧穿透
 * 3. 地面环语义：2D 水平距离 + WaveHalfHeight 高度窗（跳太高可躲过波头）
 * 4. 遮挡：波心→目标射线（可配通道）被几何挡住的目标免伤（波不穿墙）
 * 5. 单波单次：HitActors 去重，同一目标整个波只结算一次
 * 6. 距离降挡：水平距离超过 FullTierRadius 的目标击飞挡位降一档（沿用 Blast 语义）
 * 7. 伤害统一走 UCCombatDamageLibrary::ApplyDamageEffect
 * 8. 网络：bReplicates，仅复制 CurrentRadius/WaveFX（OnRep 驱动客户端表现）；伤害/遮挡仅服务端
 * 9. 表现：Niagara 环可用 User 浮点参数（WaveRadiusParameter）驱动半径，
 *    或按 VFXReferenceRadius 将特效组件均匀缩放到当前半径（二选一，可叠加）；
 *    另有 DrawDebugCircle 实时环（bDrawDebug 或 ACDebugActor 统一开启）
 */
UCLASS()
class ACTIONDEMO_API ACShockwaveActor : public AActor
{
	GENERATED_BODY()

public:
	ACShockwaveActor();

	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/**
	 * 注入伤害参数与扩散配置（服务端生成后立即调用一次）
	 * @param InDamageParams 伤害参数包（SourceActor 必填；Target/HitResult 由波逐目标填充）
	 * @param InInitialRadius 起始半径（中心目标在首帧环带内即被命中）
	 * @param InInitialSpeed 波前初速 (cm/s)
	 * @param InWaveAcceleration 波前加速度 (cm/s²)
	 * @param InMaxSpeed 波前速度上限 (cm/s，<=0 不封顶)
	 * @param InMaxRadius 最大扩散半径（到达即消散）
	 * @param InWaveHalfHeight 地面环半高（目标相对波心 |ΔZ| 超出则免伤）
	 * @param InWaveFX 波环特效（可用 WaveRadiusParameter 驱动半径）
	 * @param bInDowngradeTierByDistance 是否按距离对击飞挡位降档
	 * @param InFullTierRadius 满挡半径（水平距离超过则降一档）
	 * @param bInDrawDebug 是否绘制实时波环/命中 Debug
	 */
	UFUNCTION(BlueprintCallable, Category = "Shockwave|Init")
	void InitializeShockwave(const FCDamageEffectParams& InDamageParams,
	                         float InInitialRadius, float InInitialSpeed, float InWaveAcceleration,
	                         float InMaxSpeed, float InMaxRadius, float InWaveHalfHeight,
	                         UNiagaraSystem* InWaveFX,
	                         bool bInDowngradeTierByDistance, float InFullTierRadius,
	                         bool bInDrawDebug = true);

protected:
	virtual void BeginPlay() override;

	/** 波前推进一帧：环带收集新目标并逐个结算，推进半径状态与表现 */
	void AdvanceWave(float DeltaTime);

	/** 单目标结算（距离降挡 + 统一伤害库） */
	void ApplyDamageToTarget(AActor* Target, float HorizontalDistance);

	/** 遮挡检测：波心→目标射线被几何挡住返回 true（忽略自己与目标） */
	bool IsOccluded(const FVector& WaveCenter, AActor* Target) const;

	/** 更新波前表现（Niagara 半径参数/缩放 + 调试环） */
	void UpdateWaveVisuals();

	UFUNCTION()
	void OnRep_CurrentRadius();

	UFUNCTION()
	void OnRep_WaveFX();

protected:
	// -------------------------------------------------------------
	// 核心组件
	// -------------------------------------------------------------
	/** 根组件（无碰撞体：判定走逐帧环带 Overlap） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	/** 波环特效组件 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNiagaraComponent> NiagaraComponent;

	// -------------------------------------------------------------
	// 伤害配置（BP_Shockwave 资产默认值配置；Notify 直出生成的自举数据源）
	// -------------------------------------------------------------
	/** 动作值基础伤害 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shockwave|Damage")
	float BaseDamage = 25.0f;

	/** 削韧破防值 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shockwave|Damage")
	float PoiseDamage = 20.0f;

	/** 攻击卡肉/顿帧时间 (秒) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shockwave|Damage")
	float HitStopDuration = 0.05f;

	/** 受击硬直等级（击飞类位移由伤害库挡位体系承担） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shockwave|Damage")
	EHitReactionLevel HitReactionLevel = EHitReactionLevel::KnockUp;

	/** 击飞强度挡位（内圈满挡，随波前距离降档衰减） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shockwave|Damage")
	EKnockupTier KnockupTier = EKnockupTier::Large;

	/** 伤害结算应用的 GameplayEffect 类 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shockwave|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	// -------------------------------------------------------------
	// 扩散配置（运行值由 InitializeShockwave 注入）
	// -------------------------------------------------------------
	/** 起始半径（中心目标在首帧环带内即被命中） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shockwave|Expansion")
	float InitialRadius = 50.0f;

	/** 波前初速 (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shockwave|Expansion")
	float InitialSpeed = 1200.0f;

	/** 波前加速度 (cm/s²) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shockwave|Expansion")
	float WaveAcceleration = 3000.0f;

	/** 波前速度上限 (cm/s，<=0 不封顶) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shockwave|Expansion")
	float MaxSpeed = 3500.0f;

	/** 最大扩散半径（到达即消散） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shockwave|Expansion")
	float MaxRadius = 900.0f;

	// -------------------------------------------------------------
	// 地面环判定配置
	// -------------------------------------------------------------
	/** 地面环半高：目标相对波心 |ΔZ| 超出则免伤（跳太高躲过波头） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shockwave|Damage")
	float WaveHalfHeight = 200.0f;

	/** 遮挡检测通道（波心→目标射线；被挡目标免伤） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shockwave|Damage")
	TEnumAsByte<ECollisionChannel> OcclusionChannel = ECC_Visibility;

	// -------------------------------------------------------------
	// 距离降挡
	// -------------------------------------------------------------
	/** 是否按水平距离对击飞挡位降档（内圈满挡，外圈降一档） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shockwave|Damage")
	bool bDowngradeTierByDistance = true;

	/** 满挡半径（水平距离超过则击飞挡位降一档） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shockwave|Damage", meta = (EditCondition = "bDowngradeTierByDistance", EditConditionHides))
	float FullTierRadius = 250.0f;

	// -------------------------------------------------------------
	// 特效与调试
	// -------------------------------------------------------------
	/** 波环特效资产（可在 BP_Shockwave 默认值配置，或由 InitializeShockwave 注入，复制驱动客户端挂载） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing = OnRep_WaveFX, Category = "Shockwave|VFX")
	TObjectPtr<UNiagaraSystem> WaveFX = nullptr;

	/** 波环 Niagara 半径参数名（None 则不驱动；NS 内建同名 User 浮点参数控制环半径） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shockwave|VFX")
	FName WaveRadiusParameter = FName("User.WaveRadius");

	/** 特效参考半径：>0 时按 (当前半径/参考半径) 均匀缩放特效组件（适配按固定尺寸制作的 NS） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shockwave|VFX")
	float VFXReferenceRadius = 0.0f;

	/** 冲击波释放瞬间音效（复制 Actor 各端 BeginPlay 本地播，可选） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave|SFX")
	TObjectPtr<USoundBase> WaveSound = nullptr;

	/** 是否绘制实时波环 Debug（自身开启 或 ACDebugActor 统一开启） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shockwave|Debug")
	bool bDrawDebug = true;

	/** Debug 环颜色 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shockwave|Debug", meta = (EditCondition = "bDrawDebug", EditConditionHides))
	FColor DebugRingColor = FColor(255, 140, 0, 255);

	/** Debug 环保留时长 (秒) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shockwave|Debug", meta = (EditCondition = "bDrawDebug", EditConditionHides))
	float DebugDrawDuration = 0.3f;

private:
	/** 是否已被 InitializeShockwave 外部初始化（true 则 BeginPlay 跳过自举） */
	bool bInitialized = false;

	/** 伤害参数包（外部注入或 BeginPlay 自举，服务端专用） */
	UPROPERTY(BlueprintReadOnly, Category = "Shockwave|Damage", meta = (AllowPrivateAccess = "true"))
	FCDamageEffectParams DamageEffectParams;

	/** 本波已命中过的 Actor（单波单次） */
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> HitActors;

	/** 当前波前半径（复制驱动两端表现） */
	UPROPERTY(ReplicatedUsing = OnRep_CurrentRadius)
	float CurrentRadius = 0.0f;

	/** 波前当前速度 (cm/s) */
	float CurrentSpeed = 0.0f;

	/** 上一帧波前半径（环带内沿） */
	float PrevRadius = 0.0f;
};
