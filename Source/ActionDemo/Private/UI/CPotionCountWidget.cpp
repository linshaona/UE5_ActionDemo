// make by linshao

#include "UI/CPotionCountWidget.h"
#include "Player/CPlayerState.h"

void UCPotionCountWidget::InitFromPlayerState(ACPlayerState* InPlayerState)
{
	if (PlayerState.IsValid())
	{
		PlayerState->OnPotionCountChanged.RemoveDynamic(this, &UCPotionCountWidget::HandlePotionCountChanged);
	}

	PlayerState = InPlayerState;

	if (PlayerState.IsValid())
	{
		PlayerState->OnPotionCountChanged.AddDynamic(this, &UCPotionCountWidget::HandlePotionCountChanged);
		PushCurrentCount();
	}
}

void UCPotionCountWidget::NativeDestruct()
{
	if (PlayerState.IsValid())
	{
		PlayerState->OnPotionCountChanged.RemoveDynamic(this, &UCPotionCountWidget::HandlePotionCountChanged);
	}
	PlayerState = nullptr;
	Super::NativeDestruct();
}

int32 UCPotionCountWidget::GetPotionCount() const
{
	if (!PlayerState.IsValid())
	{
		return 0;
	}
	return (TrackType == EPotionTrackType::HpPotion) ? PlayerState->GetHpPotionCount()
	                                                 : PlayerState->GetManaPotionCount();
}

void UCPotionCountWidget::HandlePotionCountChanged(int32 HpCount, int32 ManaCount)
{
	PushCurrentCount();
}

void UCPotionCountWidget::PushCurrentCount()
{
	BP_OnPotionCountChanged(GetPotionCount());
}
