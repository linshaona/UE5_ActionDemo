// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "UI/CMatchResultWidget.h"
#include "CCoopResultWidget.generated.h"

/**
 * Coop 对局结果控件（蓝图静态摆进 WBP_PlayerHUD）：
 *  - CoopDefeat（全灭）：短暂提示态 + 重生倒计时（GameState 的区域重置倒计时广播驱动，
 *    重置完成阶段回 WaitingForPlayers 时随基类默认路径隐藏；无按钮，不切换输入模式）
 *  - CoopVictory（通关全部区域）：全员结算画面，接管纯 UI 输入显示鼠标供房主点重开/返回
 *    （按钮是否显示由蓝图按 IsHost 决定）
 */
UCLASS()
class ACTIONDEMO_API UCCoopResultWidget : public UCMatchResultWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

protected:
	virtual void HandleResultPhase(EMatchPhase NewPhase) override;

	/** 蓝图事件：全灭提示显示（附带倒计时总时长） */
	UFUNCTION(BlueprintImplementableEvent, Category = "CoopResult", meta = (DisplayName = "On Coop Defeat Shown"))
	void BP_OnCoopDefeatShown(float TotalDuration);

	/** 蓝图事件：全灭重生倒计时刷新（与死亡控件的 RespawnCountdownUpdate 同形，Percent 0~1） */
	UFUNCTION(BlueprintImplementableEvent, Category = "CoopResult", meta = (DisplayName = "On Coop Reset Countdown Update"))
	void BP_OnResetCountdownUpdate(float TimeRemaining, float TotalDuration, float Percent);

	/** 蓝图事件：通关结算显示（bIsHost 供蓝图决定是否摆重开/返回按钮） */
	UFUNCTION(BlueprintImplementableEvent, Category = "CoopResult", meta = (DisplayName = "On Coop Victory Shown"))
	void BP_OnCoopVictoryShown(bool bIsHost);

private:
	UFUNCTION()
	void HandleResetCountdownChanged(float TimeRemaining, float TotalDuration);

	/** 绑定/补偿时把 GS 当前倒计时值推给蓝图（防错过早于绑定的广播），并重设插值锚点 */
	void PushCurrentResetCountdown();

	// ---- 重置倒计时本地插值（广播 0.5s 粒度只做锚点校准，NativeTick 逐帧外推推给蓝图） ----

	/** 锚点：最近一次广播携带的"发送时刻剩余秒数"；<0 = 无活动倒计时 */
	float AnchorRemaining = -1.0f;

	/** 锚点记录时刻（本地 UnpausedGameTime，与外推时钟同源，暂停时倒计时一并冻结） */
	float AnchorReceivedTime = 0.0f;

	/** 锚点对应倒计时总时长（算百分比） */
	float AnchorTotal = 0.0f;

	void ClearResetCountdownAnchor();
};
