// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Notify/CBaseAnimNotifyState.h"
#include "GameplayTagContainer.h"
#include "GameplayTags/Tags.h"
#include "CInvincibleWindow.generated.h"

/**
 * 动画无敌窗口通知状态
 * 在 NotifyBegin 到 NotifyEnd 期间为角色赋予无敌标签 (Abilities.State.Invincible)
 */
UCLASS(meta = (DisplayName = "Invincible Window"))
class ACTIONDEMO_API UCInvincibleWindow : public UCBaseAnimNotifyState
{
	GENERATED_BODY()

public:
	UCInvincibleWindow();

protected:
	/** 无敌窗口期间赋予的标签，默认包含 Abilities.State.Invincible */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Invincible")
	FGameplayTagContainer Tags;

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};
