// make by linshao

#include "UI/CPvpResultWidget.h"

void UCPvpResultWidget::HandleResultPhase(EMatchPhase NewPhase)
{
	if (NewPhase == EMatchPhase::PvpFinished)
	{
		SetVisibility(ESlateVisibility::Visible);
		BP_OnPvpResultShown(IsHost(), IsLocalPlayerWinner());
		return;
	}

	Super::HandleResultPhase(NewPhase);
}
