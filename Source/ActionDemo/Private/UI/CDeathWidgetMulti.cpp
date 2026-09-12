// make by linshao

#include "UI/CDeathWidgetMulti.h"

#include "GameFramework/PlayerController.h"
#include "Player/CPlayerController.h"

void UCDeathWidgetMulti::NativeConstruct()
{
	Super::NativeConstruct();

	// 对局出结果（胜利/失败/PvP 结算）时隐藏旁观 HUD，屏幕让给结算界面
	if (const ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr)
	{
		const ACGameState* MutableGS = MatchGS; // OnMatchPhaseChanged 声明为非 const 广播，取非 const 指针
		if (ACGameState* GS = const_cast<ACGameState*>(MutableGS))
		{
			GS->OnMatchPhaseChanged.AddDynamic(this, &UCDeathWidgetMulti::HandleMatchPhaseChanged);
		}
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
	// 出结果阶段：隐藏旁观 HUD（结算界面接手；死亡/重生广播不会再触发隐藏——多人不复活）
	if (NewPhase == EMatchPhase::CoopVictory || NewPhase == EMatchPhase::CoopDefeat || NewPhase == EMatchPhase::PvpFinished)
	{
		// 输入模式不在这一侧切换：结算控件（UCMatchResultWidget）显示时会接管为 GameAndUI 并显示鼠标，
		// 两控件抢同一广播时最终状态取决于绑定顺序（脆弱），且结算按钮会因无鼠标不可点
		// 收口死亡 UI 的内部状态（Dead 标签不清除，重新挑战旅行后随 PlayerState 重建），
		// 避免 ServerTravel 重开对局时 bDeathUIActive 残留导致下一轮死亡不显示
		HandleDeathEnded();

		BP_OnMatchResult(NewPhase);
	}
}
