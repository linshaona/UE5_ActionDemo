// make by linshao

#include "UI/CDeathWidgetMulti.h"

#include "GameFramework/PlayerController.h"
#include "Player/CPlayerController.h"
#include "Utils/CGameFunctionLibrary.h"

void UCDeathWidgetMulti::NativeConstruct()
{
	Super::NativeConstruct();

	// 对局出结果（胜利/失败/PvP 结算）时隐藏旁观 HUD，屏幕让给结算界面
	if (ACGameState* GS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr)
	{
		GS->OnMatchPhaseChanged.AddDynamic(this, &UCDeathWidgetMulti::HandleMatchPhaseChanged);
	}
}

void UCDeathWidgetMulti::NativeDestruct()
{
	if (const UWorld* World = GetWorld())
	{
		if (ACGameState* GS = World->GetGameState<ACGameState>())
		{
			GS->OnMatchPhaseChanged.RemoveAll(this);
		}
	}

	Super::NativeDestruct();
}

void UCDeathWidgetMulti::HandleDeathStarted(float RespawnCountdown)
{
	if (UCGameFunctionLibrary::GetMatchMode(this) != EMatchMode::Coop)
	{
		return;
	}

	const ACGameState* GS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr;
	if (GS && (GS->GetMatchPhase() == EMatchPhase::InProgress || GS->GetMatchPhase() == EMatchPhase::Countdown))
	{
		Super::HandleDeathStarted(RespawnCountdown);
	}
}

void UCDeathWidgetMulti::EnterSpectate()
{
	// 请求服务器开始旁观：此前死亡不会自动旁观，必须走到这一步才会 unpossess 尸体并生成旁观 Pawn
	//（服务器校验 Status.Dead，未倒下/重复点击会被忽略）
	if (ACPlayerController* CPC = Cast<ACPlayerController>(GetOwningPlayer()))
	{
		CPC->ServerEnterSpectate();
	}

	// 收起提示层并切回纯游戏输入：旁观自由飞行需要独占鼠标，GameAndUI 显示的光标会挡住飞行视角
	SetVisibility(ESlateVisibility::Hidden);

	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeGameOnly GameMode;
		PC->SetInputMode(GameMode);
		PC->bShowMouseCursor = false;
	}

	BP_OnEnterSpectate();
}

void UCDeathWidgetMulti::HandleMatchPhaseChanged(EMatchPhase NewPhase)
{
	if (UCGameFunctionLibrary::GetMatchMode(this) != EMatchMode::Coop)
	{
		return;
	}

	if (NewPhase == EMatchPhase::CoopVictory || NewPhase == EMatchPhase::CoopDefeat)
	{
		// 全灭页只显示倒计时。通关页接管输入，保留它的输入模式。
		HandleDeathEnded(NewPhase == EMatchPhase::CoopDefeat);
		BP_OnMatchResult(NewPhase);
	}
}
