// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Notify/CBaseAnimNotifyState.h"
#include "GameplayTagContainer.h"
#include "GameplayTags/Tags.h"
#include "CHitReactWindow.generated.h"

class UAbilitySystemComponent;
class UAnimMontage;

/**
 * 受击硬直状态窗口通知状态 (Hit React Window)
 *
 * 放置在受击蒙太奇（AM_Hit_Combat / AM_Hit_Large / AM_Hit_Combat_Air）的硬直区间（覆盖全段
 * 或至后摇结束）：在 NotifyBegin 到 NotifyEnd 期间为角色赋予 CTags::Action::State::HitReacting。
 *
 * 配合规则：
 * - UCBaseAbility::CanActivateAbility：持有 HitReacting 时阻断所有主动技能（普攻/剑气/重击/
 *   跳跃/冲刺/喝药等），防止连段被击中瞬间下一记攻击立刻激活顶掉受击动作、直接跳回第 1 段；
 * - 豁免：GA_Dead（致死）、UCPoiseBreak（连续受击破韧倒地）、以及处于受击取消窗口
 *   (ANS_DodgeCancelWindow → Window.Cancel) 内的闪避 (CTags::Input::Dodge)；
 * - UCCombatComponent::DoDodge：同样在 HitReacting 期间拦截 Window.Cancel 之外的闪避输入。
 */
UCLASS(meta = (DisplayName = "Hit React Window"))
class ACTIONDEMO_API UCHitReactWindow : public UCBaseAnimNotifyState
{
	GENERATED_BODY()

public:
	UCHitReactWindow();

protected:
	/** 受击窗口期间赋予的标签，默认包含 Action.State.HitReacting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HitReactWindow")
	FGameplayTagContainer Tags;

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration,
	                         const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	                       const FAnimNotifyEventReference& EventReference) override;

	/** 判断受击蒙太奇是否配置了 UCHitReactWindow（含蓝图子类） */
	static bool MontageHasHitReactWindow(const UAnimMontage* Montage);

	/**
	 * 第 0 帧同步桥接（消除 PlayAnimMontage 到首次 Mesh Tick / HitStop 解冻之间的空窗）：
	 * 在 PlayAnimMontage 调用前同步赋予 HitReacting 桥接计数，返回本次桥接序列号；
	 * 后续由 UCHitReactWindow::NotifyBegin 接管并消费该桥接计数，或在提前打断时由 Montage End 回调兜底释放。
	 */
	static uint32 BeginPreTickBridge(UAbilitySystemComponent* ASC);
	static void ConsumePreTickBridge(UAbilitySystemComponent* ASC);
	static void ReleasePreTickBridgeIfMatches(UAbilitySystemComponent* ASC, uint32 Serial);
};
