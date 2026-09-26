// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CTeamListWidget.generated.h"

class ACPlayerState;
class UCTeammateRowWidget;
class UVerticalBox;

/**
 * 协作队友面板（左侧列表，仅 Coop 对局显示；由 ACPlayerController 在对局 HUD 创建时一并生成）
 *
 * 行管理（引擎没有玩家加入/离开事件，低频轮询最稳）：
 *  - 0.5s 轮询 GameState->PlayerArray，只负责行的"增删"：新玩家建行、离开销毁行（行顺序 = 加入顺序）
 *  - 行内血量/倒下/名字为事件驱动即时刷新，不走本轮询（见 UCTeammateRowWidget）
 *  - 排除自己（自己的状态在主 HUD 上）；非 Coop（含单机/无 GameState）整块隐藏并清空行
 *
 * WBP 结构要求：根下放 VerticalBox 并命名 "RowsBox"（行容器）；行样式另建 WBP_TeammateRow
 * （继承 UCTeammateRowWidget）填入 RowClass。未配置 RowClass 时 C++ 软路径兜底加载 WBP_TeammateRowWidget，
 * 加载失败再退 C++ 原生行类（无样式）。
 */
UCLASS()
class ACTIONDEMO_API UCTeamListWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

protected:
	/** 行增删轮询（0.5s）：对比 PlayerArray 与现有行集合 */
	UFUNCTION()
	void RefreshRows();

	/** 移除所有行（离开协作/控件销毁时） */
	void ClearRows();

	/** 查找已存在的某玩家行 */
	UCTeammateRowWidget* FindRowByPlayerState(const ACPlayerState* InPlayerState) const;

	/** 蓝图事件：新队友行已创建并初始化（可用于入场动画等） */
	UFUNCTION(BlueprintImplementableEvent, Category = "TeamList", meta = (DisplayName = "On Teammate Row Added"))
	void BP_OnRowAdded(UCTeammateRowWidget* Row, ACPlayerState* PlayerState);

	/** 行容器（WBP 中命名 "RowsBox"；缺失时行无法入树，仅警告一次） */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UVerticalBox> RowsBox;

	/** 行控件类（BP 中配置为 WBP_TeammateRow；缺省回落 C++ 原生行类） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "TeamList")
	TSubclassOf<UCTeammateRowWidget> RowClass;

private:
	/** 已创建的队友行（顺序与 PlayerArray 加入顺序一致） */
	UPROPERTY()
	TArray<TObjectPtr<UCTeammateRowWidget>> Rows;

	/** 行容器缺失警告只打一次（轮询每 0.5s 触发） */
	bool bRowsBoxWarned = false;

	/** 诊断日志去重键（玩家数/行数/RowsBox 子项数变化才打一条，防 0.5s 轮询刷屏） */
	FString LastRowDiagKey;

	FTimerHandle RefreshTimerHandle;
};
