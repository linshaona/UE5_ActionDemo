// make by linshao

#include "UI/CMatchResultWidget.h"

#include "Components/Button.h"
#include "Engine/GameViewportClient.h"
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
	if (RestartButton)
	{
		RestartButton->OnClicked.AddDynamic(this, &UCMatchResultWidget::HandleRestartClicked);
	}
	if (ExitButton)
	{
		ExitButton->OnClicked.AddDynamic(this, &UCMatchResultWidget::HandleQuitGameClicked);
	}
	if (TitleButton)
	{
		TitleButton->OnClicked.AddDynamic(this, &UCMatchResultWidget::HandleReturnToTitleClicked);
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

	if (RestartButton)
	{
		RestartButton->OnClicked.RemoveAll(this);
	}
	if (ExitButton)
	{
		ExitButton->OnClicked.RemoveAll(this);
	}
	if (TitleButton)
	{
		TitleButton->OnClicked.RemoveAll(this);
	}

	// 结算页若接管了 UI 输入，销毁前必须恢复：ServerTravel（重开对局）会销毁控件但不复位
	// GameViewportClient 的忽略输入位——不在析构收口则旅行后的新世界全员输入冻结
	RestoreResultPageInput();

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

void UCMatchResultWidget::OnRestartClicked()
{
	// 基类默认：房主直接重开（协作流程）；PvP 子类覆写为双方确认流程
	RestartMatch();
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
	return Phase == EMatchPhase::CoopVictory || Phase == EMatchPhase::CoopDefeat
		|| Phase == EMatchPhase::PvpFinished || Phase == EMatchPhase::SingleVictory;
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
	RestoreResultPageInput();
	BP_OnResultHidden();
}

void UCMatchResultWidget::ShowResultPage(bool bCaptureUIInput)
{
	bResultPageVisible = true;
	SetVisibility(bCaptureUIInput ? ESlateVisibility::Visible : ESlateVisibility::HitTestInvisible);

	if (bCaptureUIInput)
	{
		bUIInputCaptured = true;
		ApplyUIInputMode();
	}
}

void UCMatchResultWidget::RestoreResultPageInput()
{
	if (!bUIInputCaptured)
	{
		return;
	}
	bUIInputCaptured = false;

	// 拥有者 PC 优先；旅行拆世界时 PC 可能先于控件销毁，回落世界首个 PC；
	// 都取不到时直接清 GameViewportClient 的忽略输入位（该标志挂在 GameViewportClient 上
	// 跨旅行存活，属于 GameInstance，不复位则进入新关卡后完全无法控制）
	APlayerController* PC = GetOwningPlayer();
	if (!PC)
	{
		PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	}
	if (PC)
	{
		FInputModeGameOnly GameMode;
		PC->SetInputMode(GameMode);
		PC->bShowMouseCursor = false;
	}
	else if (UGameViewportClient* ViewportClient = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
	{
		ViewportClient->SetIgnoreInput(false);
	}
}
