// make by linshao

#include "UI/CPlayerNameplateWidget.h"

#include "Character/CPlayerCharacter.h"
#include "Components/TextBlock.h"
#include "Network/CGameState.h"
#include "Player/CPlayerState.h"
#include "TimerManager.h"

void UCPlayerNameplateWidget::InitFromPlayer(ACPlayerCharacter* InPlayer)
{
	OwnerPlayer = InPlayer;

	// 轮询只启动一次（BeginPlay 与 OnRep_PlayerState 双时机推送，幂等）
	if (!UpdateTimerHandle.IsValid())
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(UpdateTimerHandle, this, &UCPlayerNameplateWidget::UpdateDisplay, 0.25f, true);
		}
	}
	UpdateDisplay();
}

void UCPlayerNameplateWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(UpdateTimerHandle);
	}

	Super::NativeDestruct();
}

void UCPlayerNameplateWidget::UpdateDisplay()
{
	const ACPlayerCharacter* Player = OwnerPlayer.Get();
	const UWorld* World = GetWorld();
	const ACGameState* MatchGS = World ? World->GetGameState<ACGameState>() : nullptr;
	const ACPlayerState* PS = Player ? Cast<ACPlayerState>(Player->GetPlayerState()) : nullptr;

	// 仅协作对局显示（单机无 GameState、PvP 均隐藏）；自己的名牌由组件 bOwnerNoSee 保证不可见
	const bool bShow = MatchGS && MatchGS->GetMatchMode() == EMatchMode::Coop && PS;
	SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	if (bShow && NameText)
	{
		NameText->SetText(FText::FromString(PS->GetPlayerName()));
	}
}
