// make by linshao

#include "UI/CTeammateRowWidget.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/CBaseAttributeSet.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerState.h"
#include "GameplayTags/Tags.h"
#include "Player/CPlayerState.h"
#include "TimerManager.h"

UCTeammateRowWidget::UCTeammateRowWidget()
{
	// 行控件固定展示血量：默认属性即 Health/MaxHealth（WBP 无需再配）
	Attribute = UCBaseAttributeSet::GetHealthAttribute();
	MaxAttribute = UCBaseAttributeSet::GetMaxHealthAttribute();
}

void UCTeammateRowWidget::NativeDestruct()
{
	UnbindDeadTag();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(NameRefreshTimerHandle);
	}

	// 血量属性委托由父类清理
	Super::NativeDestruct();
}

void UCTeammateRowWidget::InitFromPlayerState(ACPlayerState* InPlayerState)
{
	BoundPlayerState = InPlayerState;

	// 1. 血量绑定：复用父类属性委托（读初值并 BP_OnAttributeChange 通知一次）
	InitFromASC(InPlayerState ? InPlayerState->GetAbilitySystemComponent() : nullptr, InPlayerState);

	// 2. 倒下监听：Status.Dead 挂在 PlayerState 的 ASC 上（跨 pawn 存活），出现/移除即时回调
	UnbindDeadTag();
	if (UAbilitySystemComponent* ASC = InPlayerState ? InPlayerState->GetAbilitySystemComponent() : nullptr)
	{
		DeadTagHandle = ASC->RegisterGameplayTagEvent(CTags::Status::Dead, EGameplayTagEventType::NewOrRemoved)
			.AddUObject(this, &UCTeammateRowWidget::HandleDeadTagChanged);
	}
	// 初始即套用一次倒下显示（含未倒下：收管 DownedText 初始可见性，防 WBP 摆放态残留）
	RefreshDownedState(true);

	// 3. 名字：立即刷一次 + 低频轮询兜底（PlayerName 复制到达时机不可知，晚于本行创建时自愈）
	RefreshPlayerName();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(NameRefreshTimerHandle, this, &UCTeammateRowWidget::RefreshPlayerName, 0.5f, true);
	}
}

FString UCTeammateRowWidget::GetPlayerName() const
{
	const ACPlayerState* PS = BoundPlayerState.Get();
	return PS ? PS->GetPlayerName() : FString();
}

void UCTeammateRowWidget::RefreshDownedState(const bool bForce)
{
	const UAbilitySystemComponent* ASC = BoundPlayerState.IsValid() ? BoundPlayerState->GetAbilitySystemComponent() : nullptr;
	const bool bNewDowned = ASC && ASC->GetTagCount(CTags::Status::Dead) > 0;
	if (!bForce && bNewDowned == bIsDowned)
	{
		return;
	}
	bIsDowned = bNewDowned;

	// 默认表现：显隐"已倒下"文本；血条变灰等进阶样式走蓝图事件
	if (DownedText)
	{
		DownedText->SetVisibility(bIsDowned ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	BP_OnDownedStateChanged(bIsDowned);
}

void UCTeammateRowWidget::RefreshPlayerName()
{
	if (NameText && BoundPlayerState.IsValid())
	{
		NameText->SetText(FText::FromString(GetPlayerName()));
	}
}

void UCTeammateRowWidget::HandleDeadTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	RefreshDownedState();
}

void UCTeammateRowWidget::UnbindDeadTag()
{
	if (DeadTagHandle.IsValid() && BoundPlayerState.IsValid())
	{
		if (UAbilitySystemComponent* ASC = BoundPlayerState->GetAbilitySystemComponent())
		{
			// UE5.8 参数顺序：(Handle, Tag, EventType)
			ASC->UnregisterGameplayTagEvent(DeadTagHandle, CTags::Status::Dead, EGameplayTagEventType::NewOrRemoved);
		}
	}
	DeadTagHandle.Reset();
}
