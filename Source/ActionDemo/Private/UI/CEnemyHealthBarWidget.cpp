// make by linshao

#include "UI/CEnemyHealthBarWidget.h"
#include "Character/CBaseEnemyCharacter.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/CBaseAttributeSet.h"
#include "AttributeSet.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EnemyHealthBar"

void UCEnemyHealthBarWidget::InitFromEnemy(ACBaseEnemyCharacter* Enemy)
{
	if (!Enemy || OwnerEnemy.Get() == Enemy) return;

	OwnerEnemy = Enemy;

	BindToASC(Enemy->GetAbilitySystemComponent());
	RefreshDisplay();
}

void UCEnemyHealthBarWidget::NativeDestruct()
{
	UnbindFromASC();

	Super::NativeDestruct();
}

void UCEnemyHealthBarWidget::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	RefreshDisplay();
}

void UCEnemyHealthBarWidget::OnMaxHealthChanged(const FOnAttributeChangeData& Data)
{
	RefreshDisplay();
}

void UCEnemyHealthBarWidget::RefreshDisplay()
{
	const float Percent = GetHealthPercent();

	if (HealthBar)
	{
		HealthBar->SetPercent(Percent);
	}

	if (HealthText && BoundASC.IsValid())
	{
		const float Health = BoundASC->GetNumericAttribute(UCBaseAttributeSet::GetHealthAttribute());
		const float MaxHealth = BoundASC->GetNumericAttribute(UCBaseAttributeSet::GetMaxHealthAttribute());
		HealthText->SetText(FText::Format(
			LOCTEXT("HealthFormat", "{0}/{1}"),
			FText::AsNumber(FMath::RoundToInt(Health)),
			FText::AsNumber(FMath::RoundToInt(MaxHealth))
		));
	}

	// 死亡（或血量归零）自动隐藏，复活回血后恢复显示
	if (bHideWhenDead)
	{
		const bool bDead = !OwnerEnemy.IsValid() || !OwnerEnemy->GetAlive() || Percent <= 0.0f;
		SetVisibility(bDead ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}

float UCEnemyHealthBarWidget::GetHealthPercent() const
{
	const UAbilitySystemComponent* ASC = BoundASC.Get();
	if (!ASC) return 0.0f;

	const float MaxHealth = ASC->GetNumericAttribute(UCBaseAttributeSet::GetMaxHealthAttribute());
	if (MaxHealth <= 0.0f) return 0.0f;

	const float Health = ASC->GetNumericAttribute(UCBaseAttributeSet::GetHealthAttribute());
	return FMath::Clamp(Health / MaxHealth, 0.0f, 1.0f);
}

void UCEnemyHealthBarWidget::BindToASC(UAbilitySystemComponent* ASC)
{
	if (!ASC || (BoundASC.IsValid() && BoundASC.Get() == ASC)) return;

	UnbindFromASC();

	BoundASC = ASC;
	HealthChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UCBaseAttributeSet::GetHealthAttribute())
		.AddUObject(this, &UCEnemyHealthBarWidget::OnHealthChanged);
	MaxHealthChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UCBaseAttributeSet::GetMaxHealthAttribute())
		.AddUObject(this, &UCEnemyHealthBarWidget::OnMaxHealthChanged);
}

void UCEnemyHealthBarWidget::UnbindFromASC()
{
	if (UAbilitySystemComponent* ASC = BoundASC.Get())
	{
		ASC->GetGameplayAttributeValueChangeDelegate(UCBaseAttributeSet::GetHealthAttribute()).Remove(HealthChangedHandle);
		ASC->GetGameplayAttributeValueChangeDelegate(UCBaseAttributeSet::GetMaxHealthAttribute()).Remove(MaxHealthChangedHandle);
	}
	BoundASC = nullptr;
}

#undef LOCTEXT_NAMESPACE
