// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Notify/CBaseAnimNotifyState.h"
#include "GameplayTagContainer.h"
#include "GameplayTags/Tags.h"
#include "CCancelWindow.generated.h"

/**
 * 闪避取消窗口通知状态 (Cancel Window)
 *
 * 放置在攻击蒙太奇中允许"取消"的动画区间：窗口期内为角色赋予 Window.Cancel 标签，
 * 攻击进行中（Attacking / WaveAttacking / HeavyAttacking）仅当存在该标签时，
 * 闪避输入 (UCCombatComponent::DoDodge) 才会取消当前攻击；窗口外闪避输入被直接忽略。
 * 本窗口仅允许闪避取消——移动取消使用平行的 UCMoveCancelWindow (Window.MoveCancel)。
 *
 * 使用方式：在编辑器中继承本类创建蓝图 ANS（如 ANS_CancelWindow），摆放进各攻击蒙太奇的
 * 后摇/收招区间。注意：蒙太奇中未放置本 ANS 的攻击将无法被闪避取消。
 */
UCLASS(meta = (DisplayName = "Cancel Window"))
class ACTIONDEMO_API UCCancelWindow : public UCBaseAnimNotifyState
{
	GENERATED_BODY()

public:
	UCCancelWindow();

protected:
	/** 取消窗口期间赋予的标签，默认包含 Window.Cancel */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CancelWindow")
	FGameplayTagContainer Tags;

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration,
	                         const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	                       const FAnimNotifyEventReference& EventReference) override;
};
