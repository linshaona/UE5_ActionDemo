// make by linshao

#include "UI/CMatchOverlayWidget.h"

#include "AbilitySystem/CBaseAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Character/CBossEnemy.h"
#include "Components/Border.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/World.h"
#include "Player/CPlayerState.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "CMatchOverlay"

namespace
{
	/** 读取某个属性集的 Health/MaxHealth 比例（0~1，无数据返回 0） */
	float ReadHealthPercent(const UAbilitySystemComponent* ASC, const UAttributeSet* AttributeSet)
	{
		const UCBaseAttributeSet* BaseAS = Cast<UCBaseAttributeSet>(AttributeSet);
		if (!ASC || !BaseAS)
		{
			return 0.0f;
		}
		const float MaxHealth = ASC->GetNumericAttribute(UCBaseAttributeSet::GetMaxHealthAttribute());
		if (MaxHealth <= 0.0f)
		{
			return 0.0f;
		}
		return FMath::Clamp(ASC->GetNumericAttribute(UCBaseAttributeSet::GetHealthAttribute()) / MaxHealth, 0.0f, 1.0f);
	}

	float ReadHealthPercent(const APlayerState* PS)
	{
		const ACPlayerState* CPS = Cast<ACPlayerState>(PS);
		return CPS ? ReadHealthPercent(CPS->GetAbilitySystemComponent(), CPS->GetAttributeSet()) : 0.0f;
	}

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
	TeammatesText = MakeText(WidgetTree, FText::GetEmpty(), 12, FLinearColor(0.7f, 0.9f, 1.0f));
	OpponentNameText = MakeText(WidgetTree, FText::GetEmpty(), 12, FLinearColor(1.0f, 0.6f, 0.6f));
	BossNameText = MakeText(WidgetTree, LOCTEXT("BossName", "Boss"), 12, FLinearColor(1.0f, 0.85f, 0.4f));

	OpponentHealthBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
	OpponentHealthBar->SetFillColorAndOpacity(FLinearColor(0.9f, 0.2f, 0.2f));
	OpponentHealthBar->SetPercent(1.0f);

	BossHealthBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
	BossHealthBar->SetFillColorAndOpacity(FLinearColor(0.95f, 0.75f, 0.1f));
	BossHealthBar->SetPercent(1.0f);

	auto AddRow = [this](UWidget* Child, float TopPadding)
	{
		if (UVerticalBoxSlot* Slot = ContentBox->AddChildToVerticalBox(Child))
		{
			Slot->SetPadding(FMargin(0.0f, TopPadding, 0.0f, 0.0f));
		}
	};
	AddRow(StatusText, 0.0f);
	AddRow(TeammatesText, 4.0f);
	AddRow(OpponentNameText, 4.0f);
	AddRow(OpponentHealthBar, 2.0f);
	AddRow(BossNameText, 6.0f);
	AddRow(BossHealthBar, 2.0f);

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

	const UWorld* World = GetWorld();
	const ACGameState* MatchGS = World ? World->GetGameState<ACGameState>() : nullptr;
	if (!MatchGS)
	{
		return;
	}

	const EMatchMode Mode = MatchGS->GetMatchMode();
	const APlayerController* PC = GetOwningPlayer();
	const ACPlayerState* MyPS = PC ? Cast<ACPlayerState>(PC->PlayerState) : nullptr;
	const bool bShowPvP = Mode == EMatchMode::PvP;
	const bool bShowCoop = Mode == EMatchMode::Coop;

	// 倒计时秒数变化不在阶段委托里，随刷新一起更新
	UpdateStatusText();

	// -------------------------------------------------------------------
	// PvP：对手名字与血条
	// -------------------------------------------------------------------
	APlayerState* OpponentPS = nullptr;
	if (bShowPvP)
	{
		for (APlayerState* PS : MatchGS->PlayerArray)
		{
			if (PS && PS != MyPS)
			{
				OpponentPS = PS;
				break;
			}
		}
	}
	OpponentNameText->SetVisibility(bShowPvP && OpponentPS ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	OpponentHealthBar->SetVisibility(bShowPvP && OpponentPS ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (bShowPvP && OpponentPS)
	{
		OpponentNameText->SetText(FText::FromString(OpponentPS->GetPlayerName()));
		OpponentHealthBar->SetPercent(ReadHealthPercent(OpponentPS));
	}

	// -------------------------------------------------------------------
	// 协作：队友血量列表
	// -------------------------------------------------------------------
	FString TeammatesLine;
	if (bShowCoop)
	{
		for (const APlayerState* PS : MatchGS->PlayerArray)
		{
			const ACPlayerState* Other = Cast<ACPlayerState>(PS);
			if (!Other || Other == MyPS)
			{
				continue;
			}
			TeammatesLine += FString::Printf(TEXT("%s  HP %.0f%%\n"), *Other->GetPlayerName(), ReadHealthPercent(Other) * 100.0f);
		}
		if (!TeammatesLine.IsEmpty())
		{
			TeammatesLine.RemoveFromEnd(TEXT("\n"));
		}
	}
	TeammatesText->SetVisibility(!TeammatesLine.IsEmpty() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	TeammatesText->SetText(FText::FromString(TeammatesLine));

	// -------------------------------------------------------------------
	// 协作：Boss 血条
	// -------------------------------------------------------------------
	ACBaseEnemyCharacter* Boss = bShowCoop ? MatchGS->GetBossEnemy() : nullptr;
	BossNameText->SetVisibility(Boss ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	BossHealthBar->SetVisibility(Boss ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (Boss)
	{
		BossHealthBar->SetPercent(ReadHealthPercent(Boss->GetAbilitySystemComponent(), Boss->GetAttributeSet()));
	}
}

#undef LOCTEXT_NAMESPACE
