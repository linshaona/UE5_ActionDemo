// make by linshao

#include "UI/CBossGroupHealthBarWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Character/CBaseEnemyCharacter.h"
#include "Components/PanelWidget.h"
#include "Components/VerticalBox.h"
#include "Network/CGameState.h"
#include "TimerManager.h"
#include "UI/CBossHealthBarWidget.h"

void UCBossGroupHealthBarWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (EntriesBox)
	{
		return;
	}

	// 兜底：WBP 缺省 EntriesBox（BindWidgetOptional 绑不上）时动态重建根。
	// WBP_BossGroupBar 由旧血条 WBP 复制而来，设计器树根是旧血条控件——
	// 在 Slate 构建前把根整体替换为动态 VerticalBox，旧根随之失引被 GC。
	// 动态控件命名 EntriesBox：此后 WBP 若真摆了同名面板，设计时摆件优先绑定生效。
	if (WidgetTree)
	{
		UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), FName("EntriesBox"));
		WidgetTree->RootWidget = Box;
		EntriesBox = Box;
		UE_LOG(LogTemp, Warning, TEXT("[CBossGroupHealthBar] WBP 缺少 EntriesBox 面板，已动态重建根 VerticalBox"));
	}
}

void UCBossGroupHealthBarWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (!EntryWidgetClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CBossGroupHealthBar] EntryWidgetClass 未配置（指向以 UCBossHealthBarWidget 为父类的血条 WBP），容器不工作"));
	}
	if (!EntriesBox)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CBossGroupHealthBar] WBP 缺少名为 EntriesBox 的面板控件，容器不工作"));
	}

	// 立即同步一次再进轮询：HUD 中途创建（重生/延迟入局）时首帧即上屏
	SyncEntriesTick();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(SyncTimerHandle, this, &UCBossGroupHealthBarWidget::SyncEntriesTick, 0.5f, true);
	}
}

void UCBossGroupHealthBarWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SyncTimerHandle);
	}

	Super::NativeDestruct();
}

void UCBossGroupHealthBarWidget::SyncEntriesTick()
{
	if (!EntriesBox || !EntryWidgetClass)
	{
		return;
	}

	const ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr;
	const bool bRegionEncounter = MatchGS && MatchGS->HasRegionEncounter();
	if (bRegionEncounter && MatchGS->GetMatchPhase() != EMatchPhase::InProgress)
	{
		EnsureEntryCount(0);
		return;
	}

	// 区域对局的编队可能暂未复制到本端，保持空条目直到收到 Boss。
	if (MatchGS && MatchGS->GetMatchMode() != EMatchMode::PvP
		&& (bRegionEncounter || !MatchGS->GetBossEnemies().IsEmpty()))
	{
		TArray<ACBaseEnemyCharacter*, TInlineAllocator<4>> Bosses;
		for (ACBaseEnemyCharacter* Boss : MatchGS->GetBossEnemies())
		{
			if (IsValid(Boss))
			{
				Bosses.Add(Boss);
			}
		}

		EnsureEntryCount(Bosses.Num());
		for (int32 Index = 0; Index < Entries.Num(); ++Index)
		{
			if (UCBossHealthBarWidget* Entry = Entries[Index])
			{
				Entry->SetExternalTarget(Bosses[Index]);
			}
		}
		return;
	}

	// PvP 对手和没有区域流程的旧关卡仍由单条血条自行解析目标。
	EnsureEntryCount(1);
	if (Entries.Num() > 0)
	{
		Entries[0]->ClearExternalTarget();
	}
}

void UCBossGroupHealthBarWidget::EnsureEntryCount(int32 Count)
{
	for (int32 Index = Entries.Num(); Index < Count; ++Index)
	{
		UCBossHealthBarWidget* Entry = CreateWidget<UCBossHealthBarWidget>(GetOwningPlayer(), EntryWidgetClass);
		if (!Entry)
		{
			UE_LOG(LogTemp, Error, TEXT("[CBossGroupHealthBar] 条目创建失败：%s"), *GetNameSafe(EntryWidgetClass));
			break;
		}
		if (!EntriesBox->AddChild(Entry))
		{
			UE_LOG(LogTemp, Error, TEXT("[CBossGroupHealthBar] 无法将血条加入面板：%s"), *GetNameSafe(EntriesBox));
			break;
		}
		Entries.Add(Entry);
	}

	// 收缩：移除超出数量的条目
	for (int32 Index = Entries.Num() - 1; Index >= Count; --Index)
	{
		if (UCBossHealthBarWidget* Entry = Entries[Index])
		{
			Entry->RemoveFromParent();
		}
		Entries.RemoveAt(Index, EAllowShrinking::No);
	}
}
