// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "CBaseAnimNotifyState.h"
#include "CPreInputWindow.generated.h"

/**
 * 预输入动画通知状态窗口（用于普攻连招等时机记录并消费预输入）
 */
UCLASS()
class ACTIONDEMO_API UCPreInputWindow : public UCBaseAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};
