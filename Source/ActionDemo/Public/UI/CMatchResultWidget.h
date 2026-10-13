// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "UI/CBaseMenuWidget.h"
#include "Network/CGameState.h"
#include "CMatchResultWidget.generated.h"

/**
 * 对局结果控件共享基类（纯管线，不决定显隐）：初始隐藏 + 监听对局阶段广播（含补偿）+
 * 房主/胜负判定 + 可选按钮按名绑定。阶段到版面的路由由子类 HandleResultPhase 决定：
 *  - UCCoopResultWidget：Coop 对局结果（全灭提示 + 通关结算）
 *  - UCPvpResultWidget：PvP 对局结果
 * 由各模式蓝图静态摆进 WBP_PlayerHUD（与死亡控件同模式，不动态创建）。
 *
 * 输入模式生命周期归基类收口：子类经 ShowResultPage 显示结算页（bCaptureUIInput=true 时接管
 * 纯 UI 输入供按钮点击），隐藏路径与 NativeDestruct 统一恢复游戏输入——结算页的 UI 输入态
 * 挂在 GameViewportClient 上跨 ServerTravel 存活，不在控件侧收口则重开对局后全员输入冻结。
 */
UCLASS()
class ACTIONDEMO_API UCMatchResultWidget : public UCBaseMenuWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** 重新挑战（房主按钮：以当前模式 ServerTravel 重开，客户端自动跟随并自动倒计时开局） */
	UFUNCTION(BlueprintCallable, Category = "MatchResult")
	void RestartMatch();

	/** 本机是否房主（listen server 的本地玩家） */
	UFUNCTION(BlueprintPure, Category = "MatchResult")
	bool IsHost() const;

	/** 当前对局是否已出结果（CoopVictory / CoopDefeat / PvpFinished / SingleVictory） */
	UFUNCTION(BlueprintPure, Category = "MatchResult")
	bool IsMatchResultPhase() const;

	/** 本机玩家的对局胜负（仅 PvP 有意义；胜者=WinnerPlayerState，平局双方皆非胜者） */
	UFUNCTION(BlueprintPure, Category = "MatchResult")
	bool IsLocalPlayerWinner() const;

protected:
	/**
	 * 阶段路由（子类覆写）：决定本控件在该阶段显示/隐藏/接什么输入。
	 * 基类默认：所有阶段一律隐藏并广播 BP_OnResultHidden。
	 * 显示方自行负责 SetVisibility(Visible) 与蓝图事件；隐藏路径统一走基类默认。
	 */
	virtual void HandleResultPhase(EMatchPhase NewPhase);

	/** 蓝图事件：本控件从显示态被收起（任何非结果阶段/阶段回落都会触发，幂等） */
	UFUNCTION(BlueprintImplementableEvent, Category = "MatchResult", meta = (DisplayName = "On Result Hidden"))
	void BP_OnResultHidden();

	// ---- 按钮按名绑定（可选）：点击行为在 C++ 收口，蓝图只管版面与文案；无同名按钮则自动失配，不需要就不摆 ----

	/** [重开] 按钮（蓝图子类按此命名控件）：点击行为由 OnRestartClicked 路由——协作=房主直接重开，PvP=双方确认流程 */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<class UButton> RestartButton;

	/** [退出游戏] 按钮（与暂停菜单同语义：直接退出客户端） */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<class UButton> ExitButton;

	/** [返回标题] 按钮（房主端等价断开所有客户端回主菜单，客户端端自己断线离开） */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<class UButton> TitleButton;

	/** 重开按钮点击路由（子类覆写）：基类=房主直接 RestartMatch；PvP 子类覆写为 RequestRematch（双方确认） */
	virtual void OnRestartClicked();

	/**
	 * 结算页显示入口（子类 HandleResultPhase 调用）：置显示态标志并显示控件；
	 * bCaptureUIInput=true 时同时接管纯 UI 输入并显示鼠标（有按钮需要点击的页面：
	 * PvP 结算页 / Coop 通关页；全灭提示无按钮，传 false 保持死亡/旁观输入不动）
	 */
	void ShowResultPage(bool bCaptureUIInput);

	/** 结算页显示态（PvP 重开确认提示等据此守卫；显示入口置位，隐藏路径复位） */
	bool bResultPageVisible = false;

private:
	UFUNCTION()
	void HandleMatchPhaseChanged(EMatchPhase NewPhase);

	UFUNCTION()
	void HandleRestartClicked() { OnRestartClicked(); }

	UFUNCTION()
	void HandleReturnToTitleClicked() { ReturnToTitle(); }

	UFUNCTION()
	void HandleQuitGameClicked() { QuitGame(); }

	/** 恢复被结算页接管的 UI 输入（幂等，仅在已接管时生效；隐藏路径与 NativeDestruct 共用） */
	void RestoreResultPageInput();

	/** 结算页是否接管了纯 UI 输入（置位后必须在隐藏/销毁时恢复，否则输入冻结跨旅行残留） */
	bool bUIInputCaptured = false;
};
