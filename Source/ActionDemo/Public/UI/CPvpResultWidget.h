// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "UI/CMatchResultWidget.h"
#include "CPvpResultWidget.generated.h"

/**
 * PvP 对局结果控件（蓝图静态摆进 WBP_PlayerHUD；PvP 玩法未实装，先留接口壳）：
 *  - PvpFinished：显示结算（bIsHost / bIsWinner 供蓝图切版面；胜负判定见基类 IsLocalPlayerWinner）
 *  - 其余阶段：隐藏（基类默认路径）
 */
UCLASS()
class ACTIONDEMO_API UCPvpResultWidget : public UCMatchResultWidget
{
	GENERATED_BODY()

protected:
	virtual void HandleResultPhase(EMatchPhase NewPhase) override;

	/** 蓝图事件：PvP 结算显示 */
	UFUNCTION(BlueprintImplementableEvent, Category = "PvpResult", meta = (DisplayName = "On Pvp Result Shown"))
	void BP_OnPvpResultShown(bool bIsHost, bool bIsLocalWinner);
};
