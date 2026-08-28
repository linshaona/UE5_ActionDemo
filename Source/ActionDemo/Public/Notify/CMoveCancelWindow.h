// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Notify/CCancelWindow.h"
#include "CMoveCancelWindow.generated.h"

/**
 * 移动取消窗口通知状态 (Move Cancel Window)
 *
 * 放置在攻击蒙太奇中允许"移动取消"的动画区间：窗口期内为角色赋予 Window.MoveCancel 标签，
 * 攻击进行中（Attacking / WaveAttacking / HeavyAttacking）只要存在该标签且有移动输入，
 * 即取消当前攻击 Ability（停止后摇蒙太奇）并恢复自由移动（UCCombatComponent::TryMoveCancelAttack）。
 *
 * 与 UCCancelWindow (Window.Cancel，仅闪避取消) 为平行的两种窗口：
 *  - UCCancelWindow      → 窗口期内只能通过闪避取消
 *  - UCMoveCancelWindow  → 窗口期内只能通过移动取消
 *
 * 使用方式：在编辑器中把本 ANS 摆放进攻击蒙太奇的后摇/收招区间。未摆放的攻击段无法被移动取消。
 */
UCLASS(meta = (DisplayName = "Move Cancel Window"))
class ACTIONDEMO_API UCMoveCancelWindow : public UCCancelWindow
{
	GENERATED_BODY()

public:
	UCMoveCancelWindow();
};
