// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Network/CGameState.h"
#include "CMatchOverlayWidget.generated.h"

class UBorder;
class UVerticalBox;
class UTextBlock;

/**
 * 联机对局极简状态 HUD（控件树由 C++ 构建，无需 WBP 资产 —— 正式界面阶段再替换）
 *
 * 左上角半透明面板展示对局阶段文字（等待加入 / 倒计时 / 战斗中 / 讨伐成功·失败 / PvP 胜负）。
 * PvP 对手血条与 Boss 血条已迁移至 WBP_PlayerHUD 底部的 UCBossHealthBarWidget（目标血条），此处不再展示。
 */
UCLASS()
class ACTIONDEMO_API UCMatchOverlayWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

protected:
	/** 代码构建控件树 */
	void BuildWidgetTree();

	/** 周期刷新（0.5s）：阶段文字（含倒计时秒数） */
	UFUNCTION()
	void RefreshPanels();

	/** 阶段变化即时刷新状态文字 */
	UFUNCTION()
	void HandlePhaseChanged(EMatchPhase NewPhase);

	void UpdateStatusText();
	FText GetPhaseText() const;

	/** 配置根控件的画布锚点（AddToViewport 之后 Slot 才可用，延迟到首次刷新执行） */
	void ConfigureRootSlotIfNeeded();

	UPROPERTY()
	TObjectPtr<UBorder> RootBorder;

	UPROPERTY()
	TObjectPtr<UVerticalBox> ContentBox;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatusText;

	/** 根画布槽位只配置一次 */
	bool bRootSlotConfigured = false;

	FTimerHandle RefreshTimerHandle;
};
