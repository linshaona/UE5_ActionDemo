// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Notify/CBaseAnimNotifyState.h"
#include "GameplayTagContainer.h"
#include "GameplayTags/Tags.h"
#include "CPerfectDodgeWindow.generated.h"

/**
 * 完美闪避极限判定窗口
 * 放在普通闪避蒙太奇的前几帧（例如 0.0s ~ 0.15s）
 */
UCLASS(meta = (DisplayName = "Perfect Dodge Window"))
class ACTIONDEMO_API UCPerfectDodgeWindow : public UCBaseAnimNotifyState
{
	GENERATED_BODY()

public:
	UCPerfectDodgeWindow();

protected:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PerfectDodge")
	FGameplayTagContainer Tags;

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};
