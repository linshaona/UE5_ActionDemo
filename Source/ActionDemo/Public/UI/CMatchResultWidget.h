// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "UI/CBaseMenuWidget.h"
#include "Network/CGameState.h"
#include "CMatchResultWidget.generated.h"

/**
 * 对局结算界面（CoopVictory / CoopDefeat / PvpFinished 时全员显示）
 *
 * 与死亡界面解耦：这是"对局结果"而非"你的死亡"——活着的玩家（如 PvP 胜者、讨伐成功的幸存者）也要看到。
 * 放在 WBP_PlayerHUD 的 Switcher 页中（每个本地玩家都有 PlayerHUD，创建时机与死亡页一致）。
 *
 * 版面由对局阶段与是否房主驱动：
 *  - 房主（listen server 本地）：结果标题 + [重新挑战]（ACMatchGameMode::RestartMatch）+ [返回标题]
 *  - 客户端：结果标题 + "等待房主选择…" + [返回标题]
 *  - 返回标题统一走 UCBaseMenuWidget::ReturnToTitle：房主端等价 ServerTravel 回主菜单（断开所有客户端），
 *    客户端端即自己断线离开
 *  - PvP 顺带显示胜负（WinnerPlayerState 与本地 PlayerState 比对）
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
};
