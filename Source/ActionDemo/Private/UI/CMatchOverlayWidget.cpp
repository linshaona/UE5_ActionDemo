// make by linshao

#include "UI/CMatchOverlayWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "CMatchOverlay"

namespace
{
	UTextBlock* MakeText(UWidgetTree* Tree, const FText& InText, int32 FontSize, FLinearColor Color)
	{
		UTextBlock* TB = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		TB->SetText(InText);
		TB->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), FontSize));
		TB->SetColorAndOpacity(FSlateColor(Color));
		return TB;
	}
}

void UCMatchOverlayWidget::NativeConstruct()
{
	Super::NativeConstruct();

	BuildWidgetTree();

	if (UWorld* World = GetWorld())
	{
		if (ACGameState* MatchGS = World->GetGameState<ACGameState>())
		{
			MatchGS->OnMatchPhaseChanged.AddDynamic(this, &UCMatchOverlayWidget::HandlePhaseChanged);
		}
		World->GetTimerManager().SetTimer(RefreshTimerHandle, this, &UCMatchOverlayWidget::RefreshPanels, 0.5f, true);
	}

	UpdateStatusText();
}

void UCMatchOverlayWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RefreshTimerHandle);
		if (ACGameState* MatchGS = World->GetGameState<ACGameState>())
		{
			MatchGS->OnMatchPhaseChanged.RemoveAll(this);
		}
	}
	Super::NativeDestruct();
}

void UCMatchOverlayWidget::BuildWidgetTree()
{
	RootBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	RootBorder->SetPadding(FMargin(12.0f, 10.0f));
	RootBorder->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.45f));

	ContentBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	RootBorder->SetContent(ContentBox);

	StatusText = MakeText(WidgetTree, LOCTEXT("MatchWaiting", "等待玩家加入…"), 16, FLinearColor::White);

	if (UVerticalBoxSlot* StatusSlot = ContentBox->AddChildToVerticalBox(StatusText))
	{
		StatusSlot->SetPadding(FMargin(0.0f));
	}

	WidgetTree->RootWidget = RootBorder;
}

void UCMatchOverlayWidget::ConfigureRootSlotIfNeeded()
{
	if (bRootSlotConfigured || !RootBorder || !RootBorder->Slot)
	{
		return;
	}

	// AddToViewport 之后根控件才有画布槽位：钉在左上角，尺寸自适应内容
	if (UCanvasPanelSlot* RootSlot = Cast<UCanvasPanelSlot>(RootBorder->Slot))
	{
		RootSlot->SetAnchors(FAnchors(0.0f, 0.0f));
		RootSlot->SetPosition(FVector2D(20.0f, 20.0f));
		RootSlot->SetAutoSize(true);
		bRootSlotConfigured = true;
	}
}

void UCMatchOverlayWidget::HandlePhaseChanged(EMatchPhase NewPhase)
{
	UpdateStatusText();
}

void UCMatchOverlayWidget::UpdateStatusText()
{
	if (!StatusText)
	{
		return;
	}
	StatusText->SetText(GetPhaseText());

	// 结果阶段放大突出显示
	const ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr;
	const bool bIsResult = MatchGS
		&& (MatchGS->GetMatchPhase() == EMatchPhase::CoopVictory
			|| MatchGS->GetMatchPhase() == EMatchPhase::CoopDefeat
			|| MatchGS->GetMatchPhase() == EMatchPhase::PvpFinished);
	if (bIsResult)
	{
		StatusText->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 22));
		StatusText->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.9f, 0.3f)));
	}
}

FText UCMatchOverlayWidget::GetPhaseText() const
{
	const ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr;
	if (!MatchGS)
	{
		return FText::GetEmpty();
	}

	switch (MatchGS->GetMatchPhase())
	{
		case EMatchPhase::WaitingForPlayers:
			return LOCTEXT("MatchWaiting", "等待玩家加入…（对局机输入 ActionDemo.Join <房主IP>）");

		case EMatchPhase::BossIntro:
			return LOCTEXT("BossIntro", "Boss 登场……（ActionDemo.SkipIntro 跳过）");

		case EMatchPhase::Countdown:
			return FText::Format(LOCTEXT("MatchCountdown", "开局倒计时：{0} 秒"), FText::AsNumber(MatchGS->GetCountdownSeconds()));

		case EMatchPhase::InProgress:
			return MatchGS->GetMatchMode() == EMatchMode::PvP
				? LOCTEXT("PvpInProgress", "对决开始！")
				: LOCTEXT("CoopInProgress", "讨伐开始！");

		case EMatchPhase::CoopVictory:
			return LOCTEXT("CoopVictory", "讨伐成功！");

		case EMatchPhase::CoopDefeat:
			return LOCTEXT("CoopDefeat", "全队倒下……讨伐失败");

		case EMatchPhase::PvpFinished:
		{
			if (const APlayerState* Winner = MatchGS->GetWinnerPlayerState())
			{
				return FText::Format(LOCTEXT("PvpWinner", "对决结束——胜者：{0}"), FText::FromString(Winner->GetPlayerName()));
			}
			return LOCTEXT("PvpDraw", "对决结束——同归于尽");
		}

		default:
			return FText::GetEmpty();
	}
}

void UCMatchOverlayWidget::RefreshPanels()
{
	ConfigureRootSlotIfNeeded();

	// 倒计时秒数变化不在阶段委托里，随刷新一起更新文字
	UpdateStatusText();
}

#undef LOCTEXT_NAMESPACE
