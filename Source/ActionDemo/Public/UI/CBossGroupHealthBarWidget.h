// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CBossGroupHealthBarWidget.generated.h"

class ACBaseEnemyCharacter;
class ACGameState;
class UCBossHealthBarWidget;
class UPanelWidget;

/**
 * Boss 血条容器（嵌在 WBP_PlayerHUD 底部，替代原单张 UCBossHealthBarWidget 的槽位）
 *
 * 0.5s 轮询把对局状态同步成一列血条条目（条目复用 UCBossHealthBarWidget，生命周期归本容器）：
 * - Coop 且 GS 已登记 Boss 编队 → 一只 Boss 一条（SetExternalTarget 推送；双 Boss 即两条）
 * - 其余（PvP 对手 / Coop 等待阶段 / 单机扫场）→ 单条回落，由条目自带的目标解析驱动，行为与旧单血条一致
 *
 * WBP 结构：PanelWidget "EntriesBox"（BindWidgetOptional，缺省则容器不工作并告警）；
 * EntryWidgetClass 指向以 UCBossHealthBarWidget 为父类的血条 WBP（即原 WBP_PlayerHUD 里那张）。
 */
UCLASS()
class ACTIONDEMO_API UCBossGroupHealthBarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

protected:
	/** 轮询回调（0.5s）：GS Boss 编队 ↔ 条目同步 */
	void SyncEntriesTick();

	/** 条目数量对齐：不足则按 EntryWidgetClass 创建补齐，超出则移除（编队缩编，如区域通关清登记后） */
	void EnsureEntryCount(int32 Count);

	UPROPERTY(EditDefaultsOnly, Category = "BossGroup")
	TSubclassOf<UCBossHealthBarWidget> EntryWidgetClass;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UPanelWidget> EntriesBox;

	/** 当前条目（Coop 编队模式下与 GS BossEnemies 顺序一一对应） */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UCBossHealthBarWidget>> Entries;

	FTimerHandle SyncTimerHandle;
};
