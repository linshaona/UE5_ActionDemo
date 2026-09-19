// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CPotionCountWidget.generated.h"

class ACPlayerState;

/** 追踪哪种药水（UMG 子类里配置，一个类服务两种药水） */
UENUM(BlueprintType)
enum class EPotionTrackType : uint8
{
	HpPotion   UMETA(DisplayName = "HP 药"),
	ManaPotion UMETA(DisplayName = "Mana 药")
};

/**
 * 药水数量小部件（与 UCAttributeWidget 同构：数据源是 PlayerState 的药水数量而非 ASC 属性）
 * UMG 子类配置 TrackType，监听 PlayerState 的 OnPotionCountChanged 刷新显示；
 * 由 UCPlayerWidget::InitializePlayerWidget 自动发现并注入 PlayerState
 */
UCLASS()
class ACTIONDEMO_API UCPotionCountWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 绑定到指定 PlayerState 并立即推送一次当前数量 */
	UFUNCTION(BlueprintCallable, Category = "Potion")
	void InitFromPlayerState(ACPlayerState* InPlayerState);

	/** 当前追踪的药水数量 */
	UFUNCTION(BlueprintPure, Category = "Potion")
	int32 GetPotionCount() const;

	virtual void NativeDestruct() override;

protected:
	/** 蓝图事件：数量变化（含初始化时的一次），BP 子类在此更新 TextBlock/图标（=0 可置灰） */
	UFUNCTION(BlueprintImplementableEvent, Category = "Potion", meta = (DisplayName = "On Potion Count Changed"))
	void BP_OnPotionCountChanged(int32 NewCount);

protected:
	/** 追踪哪种药水 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Potion")
	EPotionTrackType TrackType = EPotionTrackType::HpPotion;

	UPROPERTY(BlueprintReadOnly, Category = "Potion")
	TWeakObjectPtr<ACPlayerState> PlayerState;

private:
	/** PlayerState 数量广播回调（两种药水共用一个委托，按 TrackType 过滤） */
	UFUNCTION()
	void HandlePotionCountChanged(int32 HpCount, int32 ManaCount);

	/** 把当前数量推给蓝图 */
	void PushCurrentCount();
};
