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
	if (NewPhase != EMatchPhase::CoopVictory && NewPhase != EMatchPhase::CoopDefeat && NewPhase != EMatchPhase::PvpFinished)
	{
		return;
	}

	// 结算界面只给房主显示（重开/解散是房主的操作）；客户端不显示任何结算 UI，
	// 只把死亡界面切走的输入收回 GameOnly（继续旁观飞行/尸体视角，无需鼠标）。
	// 出结果阶段的输入模式在此统一收口——死亡页只隐藏自己，不碰输入模式，
	// 避免两控件抢同一广播、最终状态取决于绑定顺序的脆弱结构
	if (!IsHost())
	{
		SetVisibility(ESlateVisibility::Hidden);
		RestoreGameInputMode();
		return;
	}

	// 房主：显示结算 + GameAndUI（需要鼠标点 [重新挑战]/[返回标题]；GameAndUI 让旁观飞行不受影响）
	SetVisibility(ESlateVisibility::Visible);
	ApplyGameAndUIInputMode();
	BP_OnMatchResultShown(NewPhase, IsHost(), IsLocalPlayerWinner());
}
