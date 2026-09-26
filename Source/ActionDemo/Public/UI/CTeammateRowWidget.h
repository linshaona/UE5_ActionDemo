// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "UI/CAttributeWidget.h"
#include "CTeammateRowWidget.generated.h"

class ACPlayerState;
class UTextBlock;
struct FGameplayTag;

/**
 * 协作队友面板单行控件（UCTeamListWidget 动态创建）
 *
 * 继承 UCAttributeWidget：Attribute/MaxAttribute 默认 Health/MaxHealth，血量即时刷新走父类
 * 属性委托 + BP_OnAttributeChange 事件（与玩家主 HUD 同一套事件处理）。
 *
 * 由 InitFromPlayerState 完成初始化（UCTeamListWidget 按 GameState->PlayerArray 增删时调用）：
 * 1. 血量：父类 InitFromASC 绑定属性委托（PlayerState 上的 ASC，Mixed 复制下各端可读）
 * 2. 倒下：绑定 Status.Dead 标签事件（挂在 PlayerState 的 ASC 上跨 pawn 存活），
 *    出现/移除即时回调；C++ 自动显隐 DownedText，样式级联走 BP_OnDownedStateChanged
 * 3. 名字：C++ 直接刷新 NameText（PlayerName 复制到达时机不可知，0.5s 低频轮询兜底自愈）
 *
 * 子类 WBP 只需按名摆放可选控件：TextBlock "NameText"、ProgressBar "HealthBar"、TextBlock "DownedText"，
 * 缺省控件跳过对应显示；倒下时的进阶样式（血条变灰等）在 BP_OnDownedStateChanged 里做。
 */
UCLASS()
class ACTIONDEMO_API UCTeammateRowWidget : public UCAttributeWidget
{
	GENERATED_BODY()

public:
	UCTeammateRowWidget();

	virtual void NativeDestruct() override;

	/** 初始化为指定队友的行：绑定血量/倒下/名字数据源（幂等，重复调用先解绑旧数据源） */
	UFUNCTION(BlueprintCallable, Category = "TeamRow")
	void InitFromPlayerState(ACPlayerState* InPlayerState);

	/** 该行绑定的队友（玩家离开后 PlayerState 失效，UCTeamListWidget 据此删行） */
	UFUNCTION(BlueprintPure, Category = "TeamRow")
	ACPlayerState* GetBoundPlayerState() const { return BoundPlayerState.Get(); }

	/** 当前是否倒下（Status.Dead 标签在身） */
	UFUNCTION(BlueprintPure, Category = "TeamRow")
	bool IsDowned() const { return bIsDowned; }

	/** 队友名字（PlayerState 原生复制；服务端按加入顺序命名为 Player1~4） */
	UFUNCTION(BlueprintPure, Category = "TeamRow")
	FString GetPlayerName() const;

protected:
	/** 蓝图事件：倒下状态变化（true=刚倒下/false=起身或复活），用于血条变灰等进阶样式 */
	UFUNCTION(BlueprintImplementableEvent, Category = "TeamRow", meta = (DisplayName = "On Downed State Changed"))
	void BP_OnDownedStateChanged(bool bNewDowned);

	/** 按当前 Status.Dead 标签刷新倒下显示（状态变化时触发 BP_OnDownedStateChanged；bForce=true 用于初始化时无条件套用一次） */
	void RefreshDownedState(bool bForce = false);

	/** 名字刷新：写入 NameText（控件未摆放则跳过） */
	void RefreshPlayerName();

	/** Status.Dead 标签事件回调（出现/移除均会触发） */
	void HandleDeadTagChanged(const FGameplayTag Tag, int32 NewCount);

	/** 解除 Status.Dead 标签事件绑定 */
	void UnbindDeadTag();

	// -------------------------------------------------------------
	// 可选绑定控件（子类 WBP 按名摆放即可自动绑定，缺省则跳过对应显示）
	// -------------------------------------------------------------
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DownedText;

private:
	/** 该行对应的队友（PlayerState 上的 ASC 跨 pawn 存活，行生命周期 = 玩家在对局内） */
	TWeakObjectPtr<ACPlayerState> BoundPlayerState;

	/** 倒下状态缓存（变化沿触发 BP_OnDownedStateChanged） */
	bool bIsDowned = false;

	/** Status.Dead 标签事件句柄 */
	FDelegateHandle DeadTagHandle;

	/** 名字兜底轮询定时器（PlayerName 复制晚到自愈） */
	FTimerHandle NameRefreshTimerHandle;
};
