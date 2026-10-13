// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ACCoopRegion.generated.h"

class ACBaseEnemyCharacter;
class UAnimMontage;
class UDrawSphereComponent;
class USceneComponent;
class UTextRenderComponent;

/** 旧动态生成流程的解析条目：预置敌人流程不再消费，现仅 PIE 调试绘制附加生成点使用 */
USTRUCT()
struct FBossSpawnInfo
{
	GENERATED_BODY()

	/** 可为空 → 生成端回落 GameMode 的 BossClass */
	TSubclassOf<ACBaseEnemyCharacter> BossClass = nullptr;

	FTransform Spawn = FTransform::Identity;
};

/**
 * 附加 Boss 编队条目（主 Boss 之外的同区 Boss，双 Boss 即配置一条）
 * 类空回落主 Boss 类（BossClassOverride）；偏移零向量沿主生成点横向自动排开
 */
USTRUCT(BlueprintType)
struct FExtraBossSpawn
{
	GENERATED_BODY()

	/** 该 Boss 的类；空 → 回落主 Boss 类（BossClassOverride，再回落 GameMode 的 BossClass） */
	UPROPERTY(EditAnywhere, Category = "Region")
	TSubclassOf<ACBaseEnemyCharacter> BossClass = nullptr;

	/** 相对区域 Actor 的生成偏移；零向量 → 沿主生成点朝向的横向 ±500cm 交替排开 */
	UPROPERTY(EditAnywhere, Category = "Region")
	FVector SpawnOffset = FVector::ZeroVector;
};

/**
 * 区域检查点（关卡中按序号摆放，每个区域一个实例；single 与 coop 共用）
 *
 * 一个区域 = 一场 Boss 编队战 + 一个复活点（检查点）+ 一个开战区 + 一份可选 RegionLevel 专属内容子关卡：
 *  - 敌人预置在 RegionLevel 子关卡或 persistent 关卡（打 Region_N 标签），GM 只认领不生成；
 *  - 可参战玩家全部进入开战区 → 加载区域子关卡 → 认领预置敌人并挂待战 → 自动倒计时开局；
 *  - 编队全灭 → 区域通关：死亡的队友在本区域复活点复活，推进到下一区域；
 *  - 全员倒下 → 区域失败：卸载重载本区域子关卡恢复全部预置敌人，全队回本区域复活点重打。
 *
 * 区域的收集/认领/推进/重置由 ACGameMode 负责（single 基类，coop 继承复用）。
 * BossSpawnPoint / RevivePoint / ArenaSphere / RegionLabel 是编辑器可视化子组件（仅编辑器存在），
 * 未摆子组件时回落本 Actor 位置。PIE 内可通过 bDrawDebugInGame 绘制开战区调试圈与编队附加生成点。
 */
UCLASS()
class ACTIONDEMO_API ACCoopRegion : public AActor
{
	GENERATED_BODY()

public:
	ACCoopRegion(const FObjectInitializer& ObjectInitializer);

	int32 GetRegionIndex() const { return RegionIndex; }
	float GetArenaRadius() const { return ArenaRadius; }
	TSubclassOf<ACBaseEnemyCharacter> GetBossClassOverride() const { return BossClassOverride; }

	/** 本区域专属内容子关卡（空 = 无独立内容；流送由 ACGameState 按进入的区域驱动） */
	TSoftObjectPtr<UWorld> GetRegionLevel() const { return RegionLevel; }

	/** Boss 入场蒙太奇（认领的编队 Boss 首进开战时统一播放；空 = 纯运镜/无演出，见 BossIntroDuration） */
	UAnimMontage* GetBossIntroMontage() const { return BossIntroMontage; }

	/** 入场 CG 时长（秒）；<= 0 时取蒙太奇播放长度；蒙太奇与时长皆空 = 本区无入场 CG，进圈直接开战倒计时 */
	float GetBossIntroDuration() const { return BossIntroDuration; }

	/** 该区域是否认领此预置敌人：优先按子关卡归属，其次按区域标记/认领半径 */
	bool ContainsEnemy(const ACBaseEnemyCharacter* Enemy) const;

	/** 解析后的本区 Boss 编队（旧动态生成流程遗留；现仅 PIE 调试绘制消费，预置敌人流程不再使用） */
	TArray<FBossSpawnInfo> GetResolvedBossSpawns() const;

	FTransform GetBossSpawnTransform() const;
	FTransform GetReviveTransform() const;
	FVector GetArenaCenter() const { return GetActorLocation(); }

	virtual void Tick(float DeltaTime) override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region")
	int32 RegionIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region", meta = (ClampMin = "100"))
	float ArenaRadius = 900.0f;

	/** 预置敌人认领半径（cm）：用于 persistent 关卡摆放但未打区域标记的敌人 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region", meta = (ClampMin = "100"))
	float EnemyClaimRadius = 1800.0f;

	/** 兼容旧动态生成流程的类覆写：预置敌人流程不再消费（敌人直接摆在子关卡/场景中） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region")
	TSubclassOf<ACBaseEnemyCharacter> BossClassOverride;

	/**
	 * 本区域专属环境内容的子关卡（按世界坐标原地搭建，与主关卡对位；空 = 该区域无独立内容）。
	 * 进入本区域开战区时由对局流程全端动态加载、进入其他区域时卸载（见 ACGameState::ApplyRegionStreaming）。
	 * 区域间过渡地面、灯光、NavMeshBoundsVolume、PlayerStart 与本 Actor 本体必须留在 persistent 关卡
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region")
	TSoftObjectPtr<UWorld> RegionLevel;

	/** 兼容旧动态生成流程的附加编队配置：预置敌人流程不再消费，仅调试绘制回落展示 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region")
	TArray<FExtraBossSpawn> ExtraBosses;

	/**
	 * Boss 入场 CG 蒙太奇（服务器播给认领的编队 Boss，PlayAnimMontage 复制到各端）。
	 * 仅区域首进触发；失败重载重打、重进不播；空且时长为 0 = 本区无入场 CG
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region|BossIntro")
	TObjectPtr<UAnimMontage> BossIntroMontage;

	/** 入场 CG 时长（秒）；<= 0 时取 BossIntroMontage 播放长度 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region|BossIntro", meta = (ClampMin = "0"))
	float BossIntroDuration = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region|Debug")
	bool bDrawDebugInGame = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Region")
	TObjectPtr<USceneComponent> BossSpawnPoint;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Region")
	TObjectPtr<USceneComponent> RevivePoint;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Region")
	TObjectPtr<UDrawSphereComponent> ArenaSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Region")
	TObjectPtr<UTextRenderComponent> RegionLabel;
};
