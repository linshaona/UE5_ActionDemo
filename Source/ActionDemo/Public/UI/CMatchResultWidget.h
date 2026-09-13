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

	/** 当前对局是否已出结果（CoopVictory / CoopDefeat / PvpFinished） */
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

	// ---- 按钮按名绑定（可选）：点击行为在 C++ 收口，蓝图只管版面与文案；无同名按钮则自动失配 ----

	/** [重新挑战] 按钮（房主操作：ServerTravel 重开对局） */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<class UButton> SpectateButton;

	/** [返回标题] 按钮（房主端等价断开所有客户端回主菜单，客户端端自己断线离开） */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<class UButton> ExitButton;

private:
	UFUNCTION()
	void HandleMatchPhaseChanged(EMatchPhase NewPhase);

	UFUNCTION()
	void HandleRestartClicked() { RestartMatch(); }

	UFUNCTION()
	void HandleReturnToTitleClicked() { ReturnToTitle(); }
};
