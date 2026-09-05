// make by linshao

#include "UI/CMatchResultWidget.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Network/CMatchGameMode.h"

void UCMatchResultWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 监听对局阶段变化；Widget 常驻 PlayerHUD（Switcher 页），只在结果阶段显示
	if (ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr)
	{
		MatchGS->OnMatchPhaseChanged.AddDynamic(this, &UCMatchResultWidget::HandleMatchPhaseChanged);

		// 绑定前已出结果的情况（如客户端在结果后才完成 HUD 创建）直接补一次显示
		if (IsMatchResultPhase())
		{
			HandleMatchPhaseChanged(MatchGS->GetMatchPhase());
		}
	}
}

void UCMatchResultWidget::NativeDestruct()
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

void UCMatchResultWidget::RestartMatch()
{
	// 仅房主可触发（listen server 本地直调；客户端上 GetAuthGameMode 为空，天然拒绝）
	if (ACMatchGameMode* MatchGM = GetWorld() ? GetWorld()->GetAuthGameMode<ACMatchGameMode>() : nullptr)
	{
		MatchGM->RestartMatch();
	}
}

bool UCMatchResultWidget::IsHost() const
{
	// listen server 上本地控制器即房主；客户端世界没有权威 GameMode
	const UWorld* World = GetWorld();
	return World && World->GetAuthGameMode() != nullptr && GetOwningPlayer() && GetOwningPlayer()->IsLocalController();
}

bool UCMatchResultWidget::IsMatchResultPhase() const
{
	const ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr;
	if (!MatchGS)
	{
		return false;
	}

	const EMatchPhase Phase = MatchGS->GetMatchPhase();
	return Phase == EMatchPhase::CoopVictory || Phase == EMatchPhase::CoopDefeat || Phase == EMatchPhase::PvpFinished;
}

bool UCMatchResultWidget::IsLocalPlayerWinner() const
{
	const ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr;
	if (!MatchGS || MatchGS->GetMatchMode() != EMatchMode::PvP)
	{
		return false;
	}

	// 平局（WinnerPlayerState 为空）双方都不是胜者
	return MatchGS->GetWinnerPlayerState() != nullptr
		&& GetOwningPlayer()
		&& MatchGS->GetWinnerPlayerState() == GetOwningPlayer()->PlayerState;
}

void UCMatchResultWidget::HandleMatchPhaseChanged(EMatchPhase NewPhase)
{
	if (NewPhase != EMatchPhase::CoopVictory && NewPhase != EMatchPhase::CoopDefeat && NewPhase != EMatchPhase::PvpFinished)
	{
		return;
	}

	// 结算需要鼠标点按钮；GameAndUI 让旁观中的玩家仍可自由飞行
	ApplyGameAndUIInputMode();
	BP_OnMatchResultShown(NewPhase, IsHost(), IsLocalPlayerWinner());
}
