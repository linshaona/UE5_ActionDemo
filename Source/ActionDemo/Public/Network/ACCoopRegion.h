// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ACCoopRegion.generated.h"

class ACBaseEnemyCharacter;
class UDrawSphereComponent;
class USceneComponent;
class UTextRenderComponent;

/**
 * 协作对局的区域检查点（关卡中按序号摆放，每个区域一个实例）
 *
 * 一个区域 = 一场 Boss 战 + 一个复活点（检查点）+ 一个开战区：
 *  - 全员进入开战区 → 自动倒计时开局，Boss 从 Boss 生成点出现
 *  - Boss 被击杀 → 区域通关：死亡的队友在本区域复活点复活，推进到下一区域
 *  - 全员倒下 → 区域失败：全队在本区域复活点复活、Boss 重置，重打本区域
 *
 * 区域的收集与推进由 ACCoopMatchGameMode 负责（InitGame 时按 RegionIndex 排序）。
 * BossSpawnPoint / RevivePoint / ArenaSphere / RegionLabel 是编辑器可视化子组件（仅编辑器存在），
 * 未摆子组件时回落本 Actor 位置。PIE 内可通过 bDrawDebugInGame 绘制开战区调试圈。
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
