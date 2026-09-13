// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "UI/CMatchResultWidget.h"
#include "CPvpResultWidget.generated.h"

/** 本机玩家的 PvP 对局结果（结算页版面切换依据） */
UENUM(BlueprintType)
enum class EPvpMatchResult : uint8
{
	Win,    // 本机玩家获胜
	Lose,   // 本机玩家落败
	Draw    // 同归于尽平局（WinnerPlayerState 为空）
};

/**
 * PvP 对局结果控件（蓝图静态摆进 WBP_PlayerHUD；版面与三态文案在 WBP_PvpResult 中实现）：
 *  - PvpFinished：显示结算页并接管 UI 输入（死亡页已在 PvP 中跳过，本控件是对局结束的唯一出口）
 *  - 其余阶段：隐藏（基类默认路径）
 *  - 双方确认重开流程：本机点 [重开] → 置灰 + BP_OnRematchPendingConfirm（"等待对方确认"）；
 *    对方确认到达 → BP_OnOpponentRequestedRematch（"对方想要再来一次，点击继续"）；
 *    双方都确认 → 服务器自动 ServerTravel 重开，页面随旧世界销毁
 */
UCLASS()
class ACTIONDEMO_API UCPvpResultWidget : public UCMatchResultWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

protected:
	virtual void HandleResultPhase(EMatchPhase NewPhase) override;
	virtual void OnRestartClicked() override;

	/** 蓝图事件：结算页显示（蓝图按 Result 切 胜利/失败/平局 版面） */
	UFUNCTION(BlueprintImplementableEvent, Category = "PvpResult", meta = (DisplayName = "On Pvp Result Shown"))
	void BP_OnPvpResultShown(EPvpMatchResult Result);

	/** 蓝图事件：本机已点重开（蓝图置灰 [重开] 按钮并提示"等待对方确认"） */
	UFUNCTION(BlueprintImplementableEvent, Category = "PvpResult", meta = (DisplayName = "On Rematch Pending Confirm"))
	void BP_OnRematchPendingConfirm();

	/** 蓝图事件：对方已点重开而本机未点（蓝图提示"对方想要再来一次，点击继续"，可高亮 [重开] 按钮） */
	UFUNCTION(BlueprintImplementableEvent, Category = "PvpResult", meta = (DisplayName = "On Opponent Requested Rematch"))
	void BP_OnOpponentRequestedRematch();

	/** 本机对局结果（结算页显示时计算；WinnerPlayerState 空=平局） */
	UFUNCTION(BlueprintPure, Category = "PvpResult")
	EPvpMatchResult GetLocalPvpResult() const;

	/** 请求重开：本地即时进入"等待对方确认"态（幂等）并上报服务器；双方都确认后由服务器发起重开旅行 */
	UFUNCTION(BlueprintCallable, Category = "PvpResult")
	void RequestRematch();

private:
	UFUNCTION()
	void HandleRematchConfirmationChanged();

	/** 对方的 PlayerState（1v1：PlayerArray 里除本机外的一个） */
	APlayerState* GetOpponentPlayerState() const;

	/** 依据当前确认集合刷新提示（显示态才消费；构造晚于对方确认时作补偿） */
	void PushRematchUiState();

	/** 本机已点重开（本地 UI 态，防重复上报；随结算页隐藏复位） */
	bool bLocalRematchRequested = false;

	/** 对方确认提示已弹过（确认广播可能多次到达，提示只发一次） */
	bool bOpponentRematchHintShown = false;
};
