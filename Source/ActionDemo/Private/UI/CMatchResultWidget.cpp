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

	// 结果控件静态摆进 HUD（与死亡控件同模式），只在结果阶段显示，其余时间隐藏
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
	HandleResultPhase(NewPhase);
}

void UCMatchResultWidget::HandleResultPhase(EMatchPhase /*NewPhase*/)
{
	// 基类默认：非本控件的结果阶段 → 隐藏并通知蓝图（幂等：已隐藏时重复隐藏无害）
	SetVisibility(ESlateVisibility::Hidden);
	BP_OnResultHidden();
}
