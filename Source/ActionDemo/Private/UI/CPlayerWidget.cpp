// make by linshao

#include "UI/CPlayerWidget.h"
#include "UI/CAttributeWidget.h"
#include "AbilitySystemComponent.h"
#include "Character/CPlayerCharacter.h"
#include "Components/CCombatComponent.h"
#include "Blueprint/WidgetTree.h"

void UCPlayerWidget::NativeDestruct()
{
	if (AvatarActor.IsValid())
	{
		if (ACPlayerCharacter* PlayerChar = Cast<ACPlayerCharacter>(AvatarActor.Get()))
		{
			if (UCCombatComponent* CombatComp = PlayerChar->GetCombatComponent())
			{
				CombatComp->OnAttackModeChanged.RemoveDynamic(this, &UCPlayerWidget::HandleAttackModeChanged);
			}
		}
	}

	RegisteredAttributeWidgets.Empty();
	Super::NativeDestruct();
}

void UCPlayerWidget::InitializePlayerWidget(UAbilitySystemComponent* InASC, AActor* InAvatarActor)
{
	if (!IsValid(InASC)) return;

	AbilitySystemComponent = InASC;
	AvatarActor = InAvatarActor;

	// 1. 递归遍历 WidgetTree 中所有的 UCAttributeWidget 子小部件并自动初始化
	if (WidgetTree)
	{
		WidgetTree->ForEachWidget([this, InASC, InAvatarActor](UWidget* ChildWidget)
		{
			if (UCAttributeWidget* AttrWidget = Cast<UCAttributeWidget>(ChildWidget))
			{
				RegisterAttributeWidget(AttrWidget);
			}
		});
	}

	// 2. 绑定战斗组件的相关委托（如攻击模式改变）
	if (ACPlayerCharacter* PlayerChar = Cast<ACPlayerCharacter>(InAvatarActor))
	{
		if (UCCombatComponent* CombatComp = PlayerChar->GetCombatComponent())
		{
			CombatComp->OnAttackModeChanged.RemoveDynamic(this, &UCPlayerWidget::HandleAttackModeChanged);
			CombatComp->OnAttackModeChanged.AddDynamic(this, &UCPlayerWidget::HandleAttackModeChanged);

			// 初始广播当前攻击模式
			BP_OnAttackModeChanged(CombatComp->GetCurAtkMode(), CombatComp->GetCurAtkMode());
		}

		BP_OnPlayerWidgetInitialized(PlayerChar);
	}
}

void UCPlayerWidget::RegisterAttributeWidget(UCAttributeWidget* InAttributeWidget)
{
	if (IsValid(InAttributeWidget))
	{
		RegisteredAttributeWidgets.AddUnique(InAttributeWidget);
		if (AbilitySystemComponent.IsValid())
		{
			InAttributeWidget->InitFromASC(AbilitySystemComponent.Get(), AvatarActor.Get());
		}
	}
}

ACPlayerCharacter* UCPlayerWidget::GetPlayerCharacter() const
{
	return Cast<ACPlayerCharacter>(AvatarActor.Get());
}

void UCPlayerWidget::HandleAttackModeChanged(int32 NewMode, int32 OldMode)
{
	BP_OnAttackModeChanged(NewMode, OldMode);
}
