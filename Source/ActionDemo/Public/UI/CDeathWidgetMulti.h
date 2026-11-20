// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "UI/CDeathWidgetBase.h"
#include "Network/CGameState.h"
#include "CDeathWidgetMulti.generated.h"

/**
 * 多人模式死亡界面 = 旁观 HUD（提示层 + 进入旁观按钮）
 *
 * Coop 战斗中倒下时显示。点击按钮后向服务器请求自由飞行旁观。
 * 全灭或通关后收起并交由结算页显示结果。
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
	virtual void HandleDeathStarted(float RespawnCountdown) override;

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
