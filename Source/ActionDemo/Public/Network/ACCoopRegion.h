// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ACCoopRegion.generated.h"

class ACBaseEnemyCharacter;
class UDrawSphereComponent;
class USceneComponent;
class UTextRenderComponent;

/** 解析完成的 Boss 生成条目（主 Boss + 附加 Boss 回落后；供 ACCoopMatchGameMode 生成消费） */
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
 * 协作对局的区域检查点（关卡中按序号摆放，每个区域一个实例）
 *
 * 一个区域 = 一场 Boss 编队战（主 Boss + ExtraBosses 附加 Boss）+ 一个复活点（检查点）+ 一个开战区：
 *  - 全员进入开战区 → 自动倒计时开局，Boss 编队从主生成点/附加点一起出现
 *  - 编队全灭 → 区域通关：死亡的队友在本区域复活点复活，推进到下一区域
 *  - 全员倒下 → 区域失败：全队在本区域复活点复活、Boss 编队重置，重打本区域
 *
 * 区域的收集与推进由 ACCoopMatchGameMode 负责（InitGame 时按 RegionIndex 排序）。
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

	/** 解析后的本区 Boss 编队（主 Boss + ExtraBosses 的类/位置回落；GM 生成时直接消费） */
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

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region")
	TSubclassOf<ACBaseEnemyCharacter> BossClassOverride;

	/**
	 * 本区域专属环境内容的子关卡（按世界坐标原地搭建，与主关卡对位；空 = 该区域无独立内容）。
	 * 进入本区域开战区时由对局流程全端动态加载、进入其他区域时卸载（见 ACGameState::ApplyRegionStreaming）。
	 * 区域间过渡地面、灯光、NavMeshBoundsVolume、PlayerStart 与本 Actor 本体必须留在 persistent 关卡
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region")
	TSoftObjectPtr<UWorld> RegionLevel;

	/** 附加 Boss 编队（主 Boss 之外；双 Boss 配一条，多 Boss 配多条） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region")
	TArray<FExtraBossSpawn> ExtraBosses;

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
