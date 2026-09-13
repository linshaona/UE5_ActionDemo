// make by linshao

#include "UI/CPvpResultWidget.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Network/CGameState.h"
#include "Player/CPlayerController.h"

void UCPvpResultWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 重开确认广播：值变化即到（服务器本端即时、客户端 OnRep）；构造晚于确认时由显示路径补偿
	if (ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr)
	{
		MatchGS->OnRematchConfirmationChanged.AddDynamic(this, &UCPvpResultWidget::HandleRematchConfirmationChanged);
	}
}

void UCPvpResultWidget::NativeDestruct()
{
	if (const UWorld* World = GetWorld())
	{
		if (ACGameState* GS = World->GetGameState<ACGameState>())
		{
			GS->OnRematchConfirmationChanged.RemoveAll(this);
		}
	}

	Super::NativeDestruct();
}

void UCPvpResultWidget::HandleResultPhase(EMatchPhase NewPhase)
{
	if (NewPhase == EMatchPhase::PvpFinished)
	{
		bOpponentRematchHintShown = false;

		// 对局已结束：显示结算页并接管纯 UI 输入（显示鼠标，按钮可点；Esc 等游戏输入随之失效）
		// 死亡页已在 PvP 中跳过，本控件是对局结束的唯一出口
		ShowResultPage(true);

		BP_OnPvpResultShown(GetLocalPvpResult());

		// 补偿：确认可能早于本控件监听绑定到达
		PushRematchUiState();
		return;
	}

	// 其余阶段（不应出现在 PvP 流程中，防御）：基类默认隐藏 + 恢复被接管的输入
	Super::HandleResultPhase(NewPhase);
	if (bResultPageVisible)
	{
		bResultPageVisible = false;
		bLocalRematchRequested = false;
	}
}

void UCPvpResultWidget::OnRestartClicked()
{
	RequestRematch();
}

void UCPvpResultWidget::RequestRematch()
{
	// 幂等：已点过重开（等待对方确认中）则忽略
	if (bLocalRematchRequested)
	{
		return;
	}

	const ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr;
	if (!MatchGS || MatchGS->GetMatchPhase() != EMatchPhase::PvpFinished)
	{
		return;
	}

	APlayerController* PC = GetOwningPlayer();
	if (!PC)
	{
		return;
	}

	bLocalRematchRequested = true;
	BP_OnRematchPendingConfirm();

	// 上报服务器（房主本地直接执行，客户端走 RPC）；登记校验在 GameState 服务器侧
	if (ACPlayerController* CPC = Cast<ACPlayerController>(PC))
	{
		CPC->ServerRequestRematch();
	}
}

EPvpMatchResult UCPvpResultWidget::GetLocalPvpResult() const
{
	const ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr;
	const APlayerState* MyPS = GetOwningPlayer() ? GetOwningPlayer()->PlayerState : nullptr;

	// 取不到状态属异常兜底，按平局呈现（不误导玩家）
	if (!MatchGS || !MyPS || MatchGS->GetMatchMode() != EMatchMode::PvP)
	{
		return EPvpMatchResult::Draw;
	}

	if (MatchGS->GetWinnerPlayerState() == nullptr)
	{
		return EPvpMatchResult::Draw;
	}
	return MatchGS->GetWinnerPlayerState() == MyPS ? EPvpMatchResult::Win : EPvpMatchResult::Lose;
}

APlayerState* UCPvpResultWidget::GetOpponentPlayerState() const
{
	const ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr;
	const APlayerState* MyPS = GetOwningPlayer() ? GetOwningPlayer()->PlayerState : nullptr;
	if (!MatchGS || !MyPS)
	{
		return nullptr;
	}

	for (const TObjectPtr<APlayerState>& Entry : MatchGS->PlayerArray)
	{
		if (APlayerState* PS = Entry.Get(); PS && PS != MyPS)
		{
			return PS;
		}
	}
	return nullptr;
}

void UCPvpResultWidget::HandleRematchConfirmationChanged()
{
	PushRematchUiState();
}

void UCPvpResultWidget::PushRematchUiState()
{
	if (!bResultPageVisible)
	{
		return;
	}

	// 本机已点：保持"等待对方确认"提示（版面已由 BP_OnRematchPendingConfirm 切换），不再重复弹事件
	if (bLocalRematchRequested || bOpponentRematchHintShown)
	{
		return;
	}

	const ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr;
	APlayerState* Opponent = GetOpponentPlayerState();
	if (MatchGS && Opponent && MatchGS->IsRematchConfirmed(Opponent))
	{
		bOpponentRematchHintShown = true;
		BP_OnOpponentRequestedRematch();
	}
}
