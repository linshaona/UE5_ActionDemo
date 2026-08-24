// make by linshao

#include "UI/CAttributeWidget.h"
#include "AbilitySystemComponent.h"
#include "Components/ProgressBar.h"

void UCAttributeWidget::NativeDestruct()
{
	ClearAttributeDelegates();
	Super::NativeDestruct();
}

void UCAttributeWidget::InitFromASC(UAbilitySystemComponent* InASC, AActor* InAvatarActor)
{
	ClearAttributeDelegates();

	if (!IsValid(InASC)) return;

	AbilitySystemComponent = InASC;
	AvatarActor = InAvatarActor;

	// 1. 绑定并读取当前属性值
	if (Attribute.IsValid())
	{
		AttributeChangeDelegateHandle = InASC->GetGameplayAttributeValueChangeDelegate(Attribute).AddUObject(this, &UCAttributeWidget::OnCurrentAttributeChanged);
		if (InASC->HasAttributeSetForAttribute(Attribute))
		{
			CurrentAttributeValue = InASC->GetNumericAttribute(Attribute);
		}
	}

	// 2. 绑定并读取最大属性值
	if (MaxAttribute.IsValid())
	{
		MaxAttributeChangeDelegateHandle = InASC->GetGameplayAttributeValueChangeDelegate(MaxAttribute).AddUObject(this, &UCAttributeWidget::OnMaxAttributeChanged);
		if (InASC->HasAttributeSetForAttribute(MaxAttribute))
		{
			CurrentMaxAttributeValue = InASC->GetNumericAttribute(MaxAttribute);
		}
	}

	// 3. 初始通知一次 UI
	BP_OnAttributeChange(CurrentAttributeValue, CurrentMaxAttributeValue, CurrentAttributeValue);
}

void UCAttributeWidget::OnCurrentAttributeChanged(const FOnAttributeChangeData& Data)
{
	const float OldValue = Data.OldValue;
	CurrentAttributeValue = Data.NewValue;
	BP_OnAttributeChange(CurrentAttributeValue, CurrentMaxAttributeValue, OldValue);
}

void UCAttributeWidget::OnMaxAttributeChanged(const FOnAttributeChangeData& Data)
{
	CurrentMaxAttributeValue = Data.NewValue;
	BP_OnAttributeChange(CurrentAttributeValue, CurrentMaxAttributeValue, CurrentAttributeValue);
}

void UCAttributeWidget::ClearAttributeDelegates()
{
	if (AbilitySystemComponent.IsValid())
	{
		if (AttributeChangeDelegateHandle.IsValid() && Attribute.IsValid())
		{
			AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(Attribute).Remove(AttributeChangeDelegateHandle);
			AttributeChangeDelegateHandle.Reset();
		}

		if (MaxAttributeChangeDelegateHandle.IsValid() && MaxAttribute.IsValid())
		{
			AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(MaxAttribute).Remove(MaxAttributeChangeDelegateHandle);
			MaxAttributeChangeDelegateHandle.Reset();
		}
	}
}

bool UCAttributeWidget::MatchesAttribute(const FGameplayAttribute& InAttribute) const
{
	return Attribute == InAttribute || MaxAttribute == InAttribute;
}

void UCAttributeWidget::SetBarUpdatePercent(const float NewValue, const float NewMaxValue, UProgressBar* ProgressBar)
{
	if (ProgressBar)
	{
		const float NewPercent = (NewMaxValue > 0.0f) ? (NewValue / NewMaxValue) : 0.0f;
		ProgressBar->SetPercent(FMath::Clamp(NewPercent, 0.0f, 1.0f));
	}
}

float UCAttributeWidget::GetAttributePercent() const
{
	return (CurrentMaxAttributeValue > 0.0f) ? FMath::Clamp(CurrentAttributeValue / CurrentMaxAttributeValue, 0.0f, 1.0f) : 0.0f;
}


