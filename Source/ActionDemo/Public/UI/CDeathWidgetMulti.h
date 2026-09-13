// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "UI/CDeathWidgetBase.h"
#include "Network/CGameState.h"
#include "CDeathWidgetMulti.generated.h"

/**
 * 多人模式死亡界面 = 旁观 HUD（提示层 + 进入旁观按钮）
 *
 * 多人不复活：倒下即由服务器转入旁观（ASpectatorPawn 自由飞行），本界面随之显示：
 *  - 沿用基类的 GameAndUI + 鼠标显示（死亡时已自动旁观，GameAndUI 下飞行输入仍可用），
 *    供玩家点击"进入旁观"按钮收起提示层
 *  - 点击进入旁观（EnterSpectate）：收起界面并切回 Game 输入（无鼠标），让旁观飞行独占输入
 *  - 监听对局阶段：出结果（胜利/失败/PvP 结算）时自动隐藏，把屏幕让给结算界面
 *    （UCoopResultWidget / UCPvpResultWidget 静态摆在 PlayerHUD 中，同由阶段广播驱动）
 */
UCLASS()
class ACTIONDEMO_API UCDeathWidgetMulti : public UCDeathWidgetBase
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** 点击"进入旁观"：收起死亡提示层并切回纯游戏输入（GameOnly、无鼠标），进入自由飞行观战 */
	UFUNCTION(BlueprintCallable, Category = "DeathUI")
	void EnterSpectate();

protected:
	/** 蓝图事件：进入旁观视角（界面已收起、输入已切游戏态），蓝图可做额外表现（音效/动画等） */
	UFUNCTION(BlueprintImplementableEvent, Category = "DeathUI", meta = (DisplayName = "On Enter Spectate"))
	void BP_OnEnterSpectate();

	/** 蓝图事件：对局出结果、旁观 UI 应隐藏（转结算界面） */
	UFUNCTION(BlueprintImplementableEvent, Category = "DeathUI", meta = (DisplayName = "On Match Result"))
	void BP_OnMatchResult(EMatchPhase ResultPhase);

private:
	UFUNCTION()
	void HandleMatchPhaseChanged(EMatchPhase NewPhase);
};
