// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CPlayerNameplateWidget.generated.h"

class ACPlayerCharacter;
class UTextBlock;

/**
 * 玩家头顶名牌控件（仅显示队友名字，coop 专属）
 *
 * 宿主为 ACPlayerCharacter 的 NameplateWidget 组件（UWidgetComponent，bOwnerNoSee 保证
 * 自己看不到自己的名牌）。UMG 无 WidgetComponent→Owner 反查 API，沿用敌人血条模式：
 * 宿主在 BeginPlay / OnRep_PlayerState 推送调用 InitFromPlayer（幂等）。
 *
 * 显示条件（本端本地判定，0.25s 低频轮询）：存在 ACGameState 且模式为 Coop，
 * 且宿主 PlayerState 已复制到位；单机/PvP 整体隐藏。名字文本同步轮询刷新
 * （PlayerName 复制到达时机不可知，轮询自愈，数据量小开销可忽略）。
 *
 * 子类 WBP 只需按名摆放可选控件：TextBlock "NameText"，缺省则跳过名字显示。
 */
UCLASS()
class ACTIONDEMO_API UCPlayerNameplateWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 宿主推送初始化：记录宿主并启动显示/名字轮询（幂等，BeginPlay 与 OnRep_PlayerState 双时机调用） */
	void InitFromPlayer(ACPlayerCharacter* InPlayer);

	/** 名牌宿主（远程队友 pawn；自己看自己的名牌已被组件 bOwnerNoSee 屏蔽） */
	UFUNCTION(BlueprintPure, Category = "Nameplate")
	ACPlayerCharacter* GetOwnerPlayer() const { return OwnerPlayer.Get(); }

protected:
	virtual void NativeDestruct() override;

	/** 显示条件与名字文本刷新（0.25s 轮询回调） */
	void UpdateDisplay();

	// -------------------------------------------------------------
	// 可选绑定控件（子类 WBP 按名摆放即可自动绑定，缺省则跳过名字显示）
	// -------------------------------------------------------------
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;

private:
	TWeakObjectPtr<ACPlayerCharacter> OwnerPlayer;

	/** 显示/名字轮询定时器（InitFromPlayer 首次调用时启动） */
	FTimerHandle UpdateTimerHandle;
};
