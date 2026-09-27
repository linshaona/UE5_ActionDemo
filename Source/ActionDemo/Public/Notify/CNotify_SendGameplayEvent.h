// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "GameplayTagContainer.h"
#include "CNotify_SendGameplayEvent.generated.h"

/**
 * 通用 GameplayEvent 发送动画通知 (AnimNotify for Sending GameplayEvents)
 *
 * 放置在蒙太奇中需要精确触发逻辑的关键帧（冲击帧、生成帧等），通过角色 ASC 发送
 * 指定 Tag 的 GameplayEvent，由监听该 Tag 的 GA (如 UCSecondaryBlast、UCEnemyNormalAttack)
 * 执行后续逻辑。替代 GASBase 迁移来的 AN_SendEventToActor 蓝图通知，可复用于任意
 * "蒙太奇关键帧 → 发事件" 需求（不同蒙太奇帧各配不同 Tag 即可）。
 */
UCLASS(meta = (DisplayName = "Send Gameplay Event"))
class ACTIONDEMO_API UCNotify_SendGameplayEvent : public UAnimNotify
{
	GENERATED_BODY()

public:
	UCNotify_SendGameplayEvent();

	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

protected:
	/** 发送给角色的 GameplayEvent Tag (默认为 CTags::Event::Combat::Blast) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GameplayEvent")
	FGameplayTag EventTag;

	/** 是否在触发帧绘制调试标记与事件名 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GameplayEvent|Debug")
	bool bDrawDebug = false;

	/** 调试线框颜色 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GameplayEvent|Debug", meta = (EditCondition = "bDrawDebug"))
	FColor DebugColor = FColor(255, 140, 0, 255); // 橙色 (Orange)

	/** 调试线框显示持续时间 (秒) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GameplayEvent|Debug", meta = (EditCondition = "bDrawDebug"))
	float DebugDrawDuration = 1.0f;
};
