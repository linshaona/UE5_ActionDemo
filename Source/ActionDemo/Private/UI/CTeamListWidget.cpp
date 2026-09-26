// make by linshao

#include "UI/CTeamListWidget.h"

#include "Network/CGameState.h"
#include "Player/CPlayerState.h"
#include "TimerManager.h"
#include "UI/CTeammateRowWidget.h"
#include "Components/VerticalBox.h"

namespace
{
	/** RowClass 未配置时的兜底：软路径加载 WBP 行类（函数级 static 仅加载一次并缓存；失败返回空，由调用方再退 C++ 原生行类）。
	 *  背景：RowClass 为 EditDefaultsOnly，实际排查发现 BP 侧配置值可能被控件树节点的旧覆盖/丢失吞掉，C++ 兜底保证行样式始终可用。 */
	TSubclassOf<UCTeammateRowWidget> LoadFallbackRowClass()
	{
		static TSubclassOf<UCTeammateRowWidget> Cached = LoadObject<UClass>(nullptr,
			TEXT("/Game/ActionDemo/UI/Widget/CoopMode/WBP_TeammateRowWidget.WBP_TeammateRowWidget_C"));
		return Cached;
	}
}

void UCTeamListWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (!RowsBox)
	{
		if (!bRowsBoxWarned)
		{
			bRowsBoxWarned = true;
			UE_LOG(LogTemp, Warning, TEXT("[UCTeamListWidget] WBP 未命名行容器 RowsBox（VerticalBox），队友行无法入树显示"));
		}
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(RefreshTimerHandle, this, &UCTeamListWidget::RefreshRows, 0.5f, true);
	}
}

void UCTeamListWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RefreshTimerHandle);
	}
	ClearRows();

	Super::NativeDestruct();
}

void UCTeamListWidget::RefreshRows()
{
	const UWorld* World = GetWorld();
	const ACGameState* MatchGS = World ? World->GetGameState<ACGameState>() : nullptr;
	const bool bCoop = MatchGS && MatchGS->GetMatchMode() == EMatchMode::Coop;

	// 非协作（单机无 GameState / PvP）：整块隐藏并清空行，回协作再重建
	if (!bCoop)
	{
		// 诊断：从协作态切出才打一条（区分"门控隐藏"与"行缺失"两种不显示原因）
		if (!LastRowDiagKey.IsEmpty())
		{
			LastRowDiagKey.Reset();
			UE_LOG(LogTemp, Display, TEXT("[UCTeamListWidget] 非协作态：整块隐藏并清空行（GS=%s）"), *GetNameSafe(MatchGS));
		}
		ClearRows();
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	SetVisibility(ESlateVisibility::Visible);

	const APlayerController* PC = GetOwningPlayer();
	const ACPlayerState* MyPS = PC ? Cast<ACPlayerState>(PC->PlayerState) : nullptr;

	// 诊断：玩家数/行数/容器子项变化才打一条，用于定位"队友列表不显示"
	const int32 RowsBoxChildCount = RowsBox ? RowsBox->GetChildrenCount() : -1;
	const FString DiagKey = FString::Printf(TEXT("%d|%d|%d"), MatchGS->PlayerArray.Num(), Rows.Num(), RowsBoxChildCount);
	if (DiagKey != LastRowDiagKey)
	{
		LastRowDiagKey = DiagKey;
		UE_LOG(LogTemp, Display, TEXT("[UCTeamListWidget] 玩家数=%d 现有行=%d RowsBox子项=%d 自身PS=%s"),
			MatchGS->PlayerArray.Num(), Rows.Num(), RowsBoxChildCount, *GetNameSafe(MyPS));
	}

	// 1. 增：按 PlayerArray（加入顺序）补缺失的队友行
	for (APlayerState* PS : MatchGS->PlayerArray)
	{
		ACPlayerState* Other = Cast<ACPlayerState>(PS);
		if (!Other || Other == MyPS || FindRowByPlayerState(Other))
		{
			continue;
		}

		// RowClass 未配置时回落：优先 WBP 行类（C++ 软路径兜底加载），再退 C++ 原生行类
		// （避免 UObject 构造函数限制，不在类构造中赋默认值）
		const TSubclassOf<UCTeammateRowWidget> FallbackRowClass = LoadFallbackRowClass();
		const TSubclassOf<UCTeammateRowWidget> EffectiveRowClass = RowClass
			? RowClass
			: (FallbackRowClass
				? FallbackRowClass
				: TSubclassOf<UCTeammateRowWidget>(UCTeammateRowWidget::StaticClass()));
		UCTeammateRowWidget* Row = CreateWidget<UCTeammateRowWidget>(this, EffectiveRowClass);
		if (!Row)
		{
			UE_LOG(LogTemp, Warning, TEXT("[UCTeamListWidget] CreateWidget 失败：行类 %s"), *EffectiveRowClass->GetName());
			continue;
		}
		if (RowsBox)
		{
			RowsBox->AddChildToVerticalBox(Row);
		}
		Row->InitFromPlayerState(Other);
		Rows.Add(Row);
		UE_LOG(LogTemp, Display, TEXT("[UCTeamListWidget] 已为 %s 创建队友行（行类 %s）"), *Other->GetPlayerName(), *EffectiveRowClass->GetName());

		BP_OnRowAdded(Row, Other);
	}

	// 2. 删：清理玩家已离开/数据失效的行
	for (int32 Index = Rows.Num() - 1; Index >= 0; --Index)
	{
		UCTeammateRowWidget* Row = Rows[Index];
		const ACPlayerState* RowPS = Row ? Row->GetBoundPlayerState() : nullptr;
		const bool bStale = !IsValid(Row) || !RowPS || !MatchGS->PlayerArray.Contains(const_cast<ACPlayerState*>(RowPS));
		if (bStale)
		{
			if (Row)
			{
				Row->RemoveFromParent();
			}
			Rows.RemoveAt(Index);
		}
	}
}

void UCTeamListWidget::ClearRows()
{
	for (UCTeammateRowWidget* Row : Rows)
	{
		if (Row)
		{
			Row->RemoveFromParent();
		}
	}
	Rows.Reset();
}

UCTeammateRowWidget* UCTeamListWidget::FindRowByPlayerState(const ACPlayerState* InPlayerState) const
{
	for (const UCTeammateRowWidget* Row : Rows)
	{
		if (Row && Row->GetBoundPlayerState() == InPlayerState)
		{
			return const_cast<UCTeammateRowWidget*>(Row);
		}
	}
	return nullptr;
}
