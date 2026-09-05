// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "UI/CDeathWidgetBase.h"
#include "Network/CGameState.h"
#include "CDeathWidgetMulti.generated.h"

/**
 * 多人模式死亡界面 = 旁观 HUD（纯提示覆盖层，无按钮）
 *
 * 多人不复活：倒下即由服务器转入旁观（ASpectatorPawn 自由飞行），本界面随之显示：
 *  - 观战提示（操作说明），无倒计时、无任何可点击元素——自由飞行需要独占鼠标键盘，
 *    离开对局走 Esc 暂停菜单（内含返回标题）
 *  - 输入模式用 Game（而非基类的 GameAndUI），保证旁观飞行可正常接收输入
 *  - 监听对局阶段：出结果（胜利/失败/PvP 结算）时自动隐藏，把屏幕让给结算界面
 *    （UCMatchResultWidget 同在 PlayerHUD 的 Switcher 中）
 */
UCLASS()
class ACTIONDEMO_API UCDeathWidgetMulti : public UCDeathWidgetBase
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** 进入旁观（保留挂点：当前由服务器在死亡时自动转入旁观，蓝图可借此做额外表现） */
	UFUNCTION(BlueprintCallable, Category = "DeathUI")
	void EnterSpectate();

protected:
	/** 蓝图事件：点击进入旁观（当前为自动进入，保留给后续手动旁观入口） */
	UFUNCTION(BlueprintImplementableEvent, Category = "DeathUI", meta = (DisplayName = "On Enter Spectate"))
	void BP_OnEnterSpectate();

	/** 蓝图事件：对局出结果、旁观 UI 应隐藏（转结算界面） */
	UFUNCTION(BlueprintImplementableEvent, Category = "DeathUI", meta = (DisplayName = "On Match Result"))
	void BP_OnMatchResult(EMatchPhase ResultPhase);

	/** 多人旁观需要完整的游戏输入（自由飞行），覆写基类的 GameAndUI */
	virtual void HandleDeathStarted(float RespawnCountdown) override;

private:
	UFUNCTION()
	void HandleMatchPhaseChanged(EMatchPhase NewPhase);
};
