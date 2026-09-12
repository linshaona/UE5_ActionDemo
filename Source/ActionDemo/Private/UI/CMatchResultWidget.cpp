// make by linshao

#include "UI/CMatchResultWidget.h"

#include "Components/Button.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Network/CMatchGameMode.h"

void UCMatchResultWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 结算控件常驻 HUD 之上（由 UCPlayerWidget 创建并叠加），只在出结果阶段显示，其余时间隐藏
	SetVisibility(ESlateVisibility::Hidden);

	// 按钮点击行为在 C++ 收口（蓝图只管版面）；未同名绑定则按钮仅剩外观，无功能
	if (SpectateButton)
	{
		SpectateButton->OnClicked.AddDynamic(this, &UCMatchResultWidget::HandleRestartClicked);
	}
	if (ExitButton)
	{
		ExitButton->OnClicked.AddDynamic(this, &UCMatchResultWidget::HandleReturnToTitleClicked);
	}

	// 监听对局阶段变化；绑定前已出结果的情况（如客户端在结果后才完成 HUD 创建）由补偿路径直接显示
	if (ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr)
	{
		MatchGS->OnMatchPhaseChanged.AddDynamic(this, &UCMatchResultWidget::HandleMatchPhaseChanged);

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

	if (SpectateButton)
	{
		SpectateButton->OnClicked.RemoveAll(this);
	}
	if (ExitButton)
	{
		ExitButton->OnClicked.RemoveAll(this);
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
	// 区域失败（CoopDefeat）= 短暂提示态：全员可见，数秒后 GameMode 把阶段拉回 WaitingForPlayers 时本控件随之隐藏。
	// 不切输入模式（无按钮操作，保持死亡/旁观时的输入；纯视觉提示）
	if (NewPhase == EMatchPhase::CoopDefeat)
	{
		SetVisibility(ESlateVisibility::Visible);
		BP_OnMatchResultShown(NewPhase, IsHost(), IsLocalPlayerWinner());
		return;
	}

	// 最终胜利 / PvP 结算 = 房主专属结算（重开/解散是房主的操作）；客户端不显示任何结算 UI，
	// 只把死亡界面切走的输入收回 GameOnly（继续旁观飞行/尸体视角，无需鼠标）。
	// 出结果阶段的输入模式在此统一收口——死亡页只隐藏自己，不碰输入模式
	if (NewPhase == EMatchPhase::CoopVictory || NewPhase == EMatchPhase::PvpFinished)
	{
		if (!IsHost())
		{
			SetVisibility(ESlateVisibility::Hidden);
			RestoreGameInputMode();
			return;
		}

		SetVisibility(ESlateVisibility::Visible);
		ApplyGameAndUIInputMode();
		BP_OnMatchResultShown(NewPhase, IsHost(), IsLocalPlayerWinner());
		return;
	}

	// 其余阶段（WaitingForPlayers / Countdown / InProgress）：隐藏（覆盖区域重置后的回落）
	SetVisibility(ESlateVisibility::Hidden);
}
