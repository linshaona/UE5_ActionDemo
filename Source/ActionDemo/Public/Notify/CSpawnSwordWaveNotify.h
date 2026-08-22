// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "GameplayTagContainer.h"
#include "CSpawnSwordWaveNotify.generated.h"

class ACSwrdWaveActor;

/**
 * 剑气生成动画通知 (AnimNotify for Spawning Sword Waves)
 *
 * 放置在攻击蒙太奇中角色挥剑甩出刀光的关键帧：
 * 1. 【默认 GAS 事件模式】：通过角色的 ASC 触发 GameplayEvent (默认 Tag: CTags.Event.Combat.SpawnSwordWave)，
 *    由 UCWaveAttack GA 统一读取当前段数的剑气配置（伤害、削韧、弹道Actor、插槽偏移等）并执行生成。
 * 2. 【独立直出模式 (可选)】：若勾选 bDirectSpawnIfNoGAS 或角色无对应 GA，Notify 也可直接在指定的插槽位置 Spawn 剑气实体。
 * 3. 【调试可视化】：支持在触发生成点绘制带朝向与旋转的立方体 (Box) 调试线框。
 */
UCLASS(meta = (DisplayName = "Spawn Sword Wave"))
class ACTIONDEMO_API UCSpawnSwordWaveNotify : public UAnimNotify
{
	GENERATED_BODY()

public:
	UCSpawnSwordWaveNotify();

	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

protected:
	// -------------------------------------------------------------
	// GAS 事件模式配置 (推荐)
	// -------------------------------------------------------------
	/** 发送给角色的 GameplayEvent Tag (默认为 CTags::Event::Combat::SpawnSwordWave) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|GAS")
	FGameplayTag EventTag;

	// -------------------------------------------------------------
	// 独立直出模式配置 (当不依赖 GA 或备用时生效)
	// -------------------------------------------------------------
	/** 当角色未激活对应 GA 或无 ASC 时，是否直接由 Notify 在插槽生成剑气 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|DirectSpawn")
	bool bDirectSpawnIfNoGAS = false;

	/** 直出模式下生成的剑气 Actor 类 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|DirectSpawn", meta = (EditCondition = "bDirectSpawnIfNoGAS"))
	TSubclassOf<ACSwrdWaveActor> DirectSwordWaveClass = nullptr;

	/** 直出模式下发射剑气的骨骼/武器插槽名称 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|DirectSpawn", meta = (EditCondition = "bDirectSpawnIfNoGAS"))
	FName DirectSpawnSocketName = NAME_None;

	/** 直出模式下剑气相对角色或插槽的世界位置生成偏移 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|DirectSpawn", meta = (EditCondition = "bDirectSpawnIfNoGAS"))
	FVector DirectSpawnOffset = FVector(100.0f, 0.0f, 0.0f);

	/** 直出模式下的基础伤害 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|DirectSpawn", meta = (EditCondition = "bDirectSpawnIfNoGAS"))
	float DirectBaseDamage = 20.0f;

	// -------------------------------------------------------------
	// 调试可视化 (Debug Visualizer)
	// -------------------------------------------------------------
	/** 是否在触发生成时绘制立方体调试线框与朝向箭头 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|Debug")
	bool bDrawDebug = true;

	/** 调试立方体半长宽尺寸 (Extent: X前向, Y宽度, Z高度) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|Debug", meta = (EditCondition = "bDrawDebug"))
	FVector DebugBoxExtent = FVector(20.0f, 110.0f, 35.0f);

	/** 调试立方体线框颜色 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|Debug", meta = (EditCondition = "bDrawDebug"))
	FColor DebugBoxColor = FColor(0, 255, 255, 255); // 青色 (Cyan)

	/** 调试立方体显示持续时间 (秒) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|Debug", meta = (EditCondition = "bDrawDebug"))
	float DebugDrawDuration = 1.5f;

	/** 调试线框厚度 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SwordWave|Debug", meta = (EditCondition = "bDrawDebug"))
	float DebugLineThickness = 2.0f;
};
