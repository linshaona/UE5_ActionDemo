// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Notify/CBaseAnimNotifyState.h"
#include "CShowPotionNotifyState.generated.h"

/**
 * 药瓶显隐通知（喝药蒙太奇专用）
 *
 * 区间 = 手伸向腰间抓瓶帧 → 喝完放下帧。Begin 显示药瓶组件、End 隐藏；
 * 蒙太奇被打断（受击 PlayAnimMontage 全停顶替）时 End 照常触发，药瓶不会残留在手上。
 * 类型无关：药瓶 Mesh 由喝药 GA 激活时推送的复制状态（OnRep）预先换好，本通知只管显隐。
 */
UCLASS(meta = (DisplayName = "Show Potion (药瓶显隐)"))
class ACTIONDEMO_API UCShowPotionNotifyState : public UCBaseAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};
