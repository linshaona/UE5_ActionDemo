// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "CSpawnShockwaveNotify.generated.h"

class ACShockwaveActor;

/**
 * 爆炸波生成动画通知 (AnimNotify for Spawning Ground Shockwave)
 *
 * 放置在攻击蒙太奇中冲击/砸地的关键帧，直接生成 ACShockwaveActor（服务端，复制到各端）。
 * 波的全部参数（伤害、扩散、特效、Debug）配置在 WaveClass 指向的资产默认值上
 * （建议建 BP_Shockwave 子类配置），波实体 BeginPlay 自举（SourceActor = 蒙太奇拥有者），
 * 不依赖任何 GA。冷却/消耗由播放该蒙太奇的技能自己承担。
 */
UCLASS(meta = (DisplayName = "Spawn Shockwave"))
class ACTIONDEMO_API UCSpawnShockwaveNotify : public UAnimNotify
{
	GENERATED_BODY()

public:
	UCSpawnShockwaveNotify();

	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

protected:
	/** 生成的爆炸波 Actor 类（建议指向配置好的 BP_Shockwave 子类；缺省用 C++ 默认值） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave|Spawn")
	TSubclassOf<ACShockwaveActor> WaveClass;

	/** 生成波心的骨骼插槽名（None 则用角色位置 + SpawnOffset） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave|Spawn")
	FName SpawnSocketName = NAME_None;

	/** 无插槽时的生成位置偏移（角色前/右/上方向组合） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave|Spawn")
	FVector SpawnOffset = FVector(0.0f, 0.0f, 0.0f);

	// -------------------------------------------------------------
	// 调试可视化
	// -------------------------------------------------------------
	/** 是否在触发生成点绘制调试标记 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave|Debug")
	bool bDrawDebug = true;

	/** 调试球体半径 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave|Debug", meta = (EditCondition = "bDrawDebug", EditConditionHides))
	float DebugSphereRadius = 20.0f;

	/** 调试标记颜色 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave|Debug", meta = (EditCondition = "bDrawDebug", EditConditionHides))
	FColor DebugColor = FColor(255, 140, 0, 255);

	/** 调试标记显示持续时间 (秒) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave|Debug", meta = (EditCondition = "bDrawDebug", EditConditionHides))
	float DebugDrawDuration = 1.5f;
};
