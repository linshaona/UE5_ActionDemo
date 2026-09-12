// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "UI/CBaseMenuWidget.h"
#include "Network/CGameState.h"
#include "CMatchResultWidget.generated.h"

/**
 * 对局结果控件（两种用途，均由对局阶段广播驱动）：
 *  - 区域失败（CoopDefeat，多区域制下的短暂提示态）：全员可见，不切输入模式，
 *    GameMode 延迟把阶段拉回 WaitingForPlayers 时自动隐藏
 *  - 最终结算（CoopVictory / PvpFinished）：仅房主显示（重开/解散是房主的操作），GameAndUI 显示鼠标；
 *    客户端不显示，只把死亡界面切走的输入收回 GameOnly
 *
 * 由 UCPlayerWidget 在 Construct 时按 ResultWidgetClass（WBP_PlayerHUD 类默认值中配置，填
 * WBP_MatchResult）创建并叠加到 HUD 之上；本控件自管显隐，其余阶段一律隐藏。
 *
 * 房主结算版面：结果标题 + [重新挑战]（ACMatchGameMode::RestartMatch，控制台调试后门）+
 * [返回标题]（UCBaseMenuWidget::ReturnToTitle，地图走 DefaultMainMenuMap）。
 * 文案由 BP_OnMatchResultShown 驱动（阶段/是否房主/PvP 胜负）。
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

	/** 本机是否房主（listen server 的本地玩家）：决定版面显示重开按钮还是等待提示 */
	UFUNCTION(BlueprintPure, Category = "MatchResult")
	bool IsHost() const;

	/** 当前对局是否已出结果（CoopVictory / CoopDefeat / PvpFinished） */
	UFUNCTION(BlueprintPure, Category = "MatchResult")
	bool IsMatchResultPhase() const;

	/** 本机玩家的对局胜负（仅 PvP 有意义；胜者=WinnerPlayerState，平局双方皆非胜者） */
	UFUNCTION(BlueprintPure, Category = "MatchResult")
	bool IsLocalPlayerWinner() const;

protected:
	/** 蓝图事件：对局出结果、结算界面应当显示（附带阶段与本机胜负，蓝图据此切文案与版面） */
	UFUNCTION(BlueprintImplementableEvent, Category = "MatchResult", meta = (DisplayName = "On Match Result Shown"))
	void BP_OnMatchResultShown(EMatchPhase ResultPhase, bool bIsHost, bool bIsLocalWinner);

private:
	UFUNCTION()
	void HandleMatchPhaseChanged(EMatchPhase NewPhase);

	// ---- 按钮按名绑定（WBP_MatchResult 由 WBP_Death_Multi 复制而来，沿用原控件名；改名后绑定自动失效，仅按钮失灵不崩溃） ----
	// 点击行为在 C++ 收口，蓝图只管版面与文案

	/** [重新挑战] 按钮（仅房主可见可点；客户端出结果时被 C++ 折叠） */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<class UButton> SpectateButton;

	/** [返回标题] 按钮（房主端等价断开所有客户端回主菜单，客户端端自己断线离开） */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<class UButton> ExitButton;

	UFUNCTION()
	void HandleRestartClicked() { RestartMatch(); }

	UFUNCTION()
	void HandleReturnToTitleClicked() { ReturnToTitle(); }
};
