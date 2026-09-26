// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CCoopModeWidget.generated.h"

class UCTeamListWidget;

/**
 * 协作模式专属 HUD 伞容器（嵌入 WBP_PlayerHUD 内，与 UCPlayerWidget 的"伞 + 嵌入子控件"结构同构）
 *
 * 职责（刻意保持很薄）：
 *  - 模式门控：0.5s 轮询 ACGameState，仅 Coop 模式整块可见，其余（单机/PvP/无 GS）Collapsed
 *    ——将来加入本容器的任何 coop 子 UI（区域倒计时/复活提示等）自动继承显隐，无需各自判模式
 *  - 数据不注入：子控件（队友列表等）数据全部来自 GameState/PlayerState，自取自驱，
 *    不需要 PlayerHUD 的 ASC 注入（UCPlayerWidget 无需感知本控件的存在）
 *
 * WBP 结构：把 WBP_TeamList 拖入本容器（可选命名 "TeamList" 自动绑定，便于蓝图直接引用）；
 * 缺省不影响运行（UCTeamListWidget 自驱动）。
 */
UCLASS()
class ACTIONDEMO_API UCCoopModeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** 嵌入的队友列表（WBP 中命名 "TeamList" 自动绑定；未命名时返回空，列表仍正常自驱） */
	UFUNCTION(BlueprintPure, Category = "CoopMode")
	UCTeamListWidget* GetTeamList() const { return TeamList.Get(); }

protected:
	/** 模式门控轮询（0.5s）：读 ACGameState 显隐整块 */
	UFUNCTION()
	void RefreshVisibility();

	/** 蓝图事件：进入协作可见态（可用于入场动画/初始刷新） */
	UFUNCTION(BlueprintImplementableEvent, Category = "CoopMode", meta = (DisplayName = "On Coop Mode Entered"))
	void BP_OnCoopModeEntered();

	/** 蓝图事件：离开协作可见态（可用于退场动画） */
	UFUNCTION(BlueprintImplementableEvent, Category = "CoopMode", meta = (DisplayName = "On Coop Mode Left"))
	void BP_OnCoopModeLeft();

	// -------------------------------------------------------------
	// 可选绑定控件（子类 WBP 按名摆放即可自动绑定，缺省则跳过）
	// -------------------------------------------------------------
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCTeamListWidget> TeamList;

private:
	/** 当前可见态缓存（变化沿触发蓝图事件） */
	bool bCoopVisible = false;

	FTimerHandle VisibilityTimerHandle;
};
