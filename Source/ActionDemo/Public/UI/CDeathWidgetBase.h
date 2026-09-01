// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "UI/CBaseMenuWidget.h"
#include "CDeathWidgetBase.generated.h"

class ACPlayerCharacter;

/**
 * 死亡界面基类（单人/多人两个子类共用的骨架，公共菜单能力由 UCBaseMenuWidget 提供）
 *
 * 职责（与 CPlayerWidget 一致的模式：C++ 出逻辑与事件，按钮与布局在 WBP 子类中制作）：
 *  - 自动跟随拥有者的 ACPlayerCharacter：死亡时回调表现事件并启动复活倒计时，重生时回调隐藏事件
 *  - 倒计时每帧经蓝图事件刷新（剩余秒数/总时长/百分比），结束时回调蓝图事件（用于启用复活按钮）
 *
 * 玩家死亡/重生时自动切 UI 输入模式并显示鼠标，隐藏时恢复 GameOnly。
 * 多人模式下在蓝图中以 Switcher 切换单人/多人死亡页。
 */
UCLASS()
class ACTIONDEMO_API UCDeathWidgetBase : public UCBaseMenuWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** 复活倒计时是否已结束（为 true 时才允许点击复活） */
	UFUNCTION(BlueprintPure, Category = "DeathUI")
	bool IsRespawnReady() const { return bCountdownFinished; }

protected:
	// ---- 蓝图事件（命名与参数风格对齐 CPlayerWidget 的 BP_On* 系列） ----

	/** 死亡界面应当显示（附带建议倒计时秒数；0 表示无倒计时信息） */
	UFUNCTION(BlueprintImplementableEvent, Category = "DeathUI", meta = (DisplayName = "On Death Shown"))
	void BP_OnDeathShown(float RespawnCountdown);

	/** 死亡界面应当隐藏（已重生/返回标题） */
	UFUNCTION(BlueprintImplementableEvent, Category = "DeathUI", meta = (DisplayName = "On Death Hidden"))
	void BP_OnDeathHidden();

	/** 复活倒计时刷新（Percent：0 开始 → 1 结束，可直接连进度条） */
	UFUNCTION(BlueprintImplementableEvent, Category = "DeathUI", meta = (DisplayName = "On Respawn Countdown Update"))
	void BP_OnRespawnCountdownUpdate(float TimeRemaining, float TotalDuration, float Percent);

	/** 复活倒计时结束（此刻起允许复活） */
	UFUNCTION(BlueprintImplementableEvent, Category = "DeathUI", meta = (DisplayName = "On Respawn Countdown Finished"))
	void BP_OnRespawnCountdownFinished();

	/** 死亡开始（C++ 内部入口，子类可扩展） */
	virtual void HandleDeathStarted(float RespawnCountdown);

	/** 死亡结束/重生（C++ 内部入口，子类可扩展） */
	virtual void HandleDeathEnded();

private:
	/** 跟随拥有者 pawn 的变化重绑角色委托（联机重生会换新 pawn） */
	void RefreshCharacterBinding();
	void BindToCharacter(ACPlayerCharacter* NewCharacter);
	void UnbindFromCharacter();

	UFUNCTION()
	void HandlePlayerDied(float RespawnCountdown);

	UFUNCTION()
	void HandlePlayerRespawned();

	UPROPERTY()
	TObjectPtr<ACPlayerCharacter> BoundCharacter;

	// 倒计时运行时状态
	bool bCountdownFinished{true};
	float CountdownRemaining{0.0f};
	float CountdownTotal{0.0f};
};
