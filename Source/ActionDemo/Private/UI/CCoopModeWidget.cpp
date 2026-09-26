// make by linshao

#include "UI/CCoopModeWidget.h"

#include "Network/CGameState.h"
#include "TimerManager.h"
#include "UI/CTeamListWidget.h"

void UCCoopModeWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 初始先按当前模式套用一次显隐（GS 尚未复制到位时按隐藏处理，轮询自愈）
	RefreshVisibility();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(VisibilityTimerHandle, this, &UCCoopModeWidget::RefreshVisibility, 0.5f, true);
	}
}

void UCCoopModeWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(VisibilityTimerHandle);
	}

	Super::NativeDestruct();
}

void UCCoopModeWidget::RefreshVisibility()
{
	const UWorld* World = GetWorld();
	const ACGameState* MatchGS = World ? World->GetGameState<ACGameState>() : nullptr;
	const bool bNewVisible = MatchGS && MatchGS->GetMatchMode() == EMatchMode::Coop;

	SetVisibility(bNewVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

	// 变化沿触发蓝图事件（初始即处于协作态也会触发一次 Entered，供入场动画/初始刷新使用）
	if (bNewVisible != bCoopVisible)
	{
		bCoopVisible = bNewVisible;
		if (bCoopVisible)
		{
			BP_OnCoopModeEntered();
		}
		else
		{
			BP_OnCoopModeLeft();
		}
	}
}
