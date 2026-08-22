// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Notify/CBaseAnimNotifyState.h"
#include "CWaveComboWindow.generated.h"

/**
 * 4段攻击连段窗口 AnimNotifyState
 * 在蒙太奇中标记连段有效窗口：
 * - NotifyBegin: 开启连段窗口，若存在预输入则自动触发下一段
 * - NotifyEnd: 关闭连段窗口
 */
UCLASS(meta = (DisplayName = "Wave Combo Window"))
class ACTIONDEMO_API UCWaveComboWindow : public UCBaseAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;
};
