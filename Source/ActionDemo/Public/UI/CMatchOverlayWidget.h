// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Network/CGameState.h"
#include "CMatchOverlayWidget.generated.h"

class UBorder;
class UVerticalBox;
class UTextBlock;
class UProgressBar;

/**
 * 联机对局极简状态 HUD（控件树由 C++ 构建，无需 WBP 资产 —— 正式界面阶段再替换）
 *
 * 左上角半透明面板展示：
 *  - 对局阶段文字（等待加入 / 倒计时 / 战斗中 / 讨伐成功·失败 / PvP 胜负）
 *  - 协作模式：队友血量列表 + Boss 血条
 *  - PvP 模式：对手名字与血条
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

	/** 周期刷新（0.5s）：血量读取与面板显隐 */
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

	UPROPERTY()
	TObjectPtr<UTextBlock> TeammatesText;

	UPROPERTY()
	TObjectPtr<UTextBlock> OpponentNameText;

	UPROPERTY()
	TObjectPtr<UProgressBar> OpponentHealthBar;

	UPROPERTY()
	TObjectPtr<UTextBlock> BossNameText;

	UPROPERTY()
	TObjectPtr<UProgressBar> BossHealthBar;

	/** 根画布槽位只配置一次 */
	bool bRootSlotConfigured = false;

	FTimerHandle RefreshTimerHandle;
};
