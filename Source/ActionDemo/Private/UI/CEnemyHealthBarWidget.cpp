// make by linshao

#include "UI/CEnemyHealthBarWidget.h"
#include "Character/CBaseEnemyCharacter.h"
#include "Character/CBaseCharacter.h"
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

void UCEnemyHealthBarWidget::InitFromASC(UAbilitySystemComponent* ASC)
{
	if (!ASC || BoundASC.Get() == ASC) return;

	BindToASC(ASC);
	RefreshDisplay();
}

void UCEnemyHealthBarWidget::NativeDestruct()
{
	UnbindFromASC();

	Super::NativeDestruct();
}

void UCEnemyHealthBarWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 屏幕空间控件组件每帧按组件可见性把控件从屏幕层移除/加回：移除会销毁 Slate 包装并触发
	// NativeDestruct→解绑 ASC 委托，而加回只重建 Slate 包装、不会重走宿主的 InitFromEnemy。
	// 这里在每次 Construct 自愈重绑，防止血条冻结在解绑瞬间的数值（死亡也不归零）
	if (OwnerEnemy.IsValid())
	{
		BindToASC(OwnerEnemy->GetAbilitySystemComponent());
		RefreshDisplay();
	}
}

void UCEnemyHealthBarWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// 兜底自愈：重新上屏不保证重触发 NativeConstruct（Slate 内容缓存时只重建包装），
	// 只要控件在绘制且尚未绑定就重绑并立即刷新一次；健康状态只付一次弱指针有效性检查
	if (OwnerEnemy.IsValid() && !BoundASC.IsValid())
	{
		BindToASC(OwnerEnemy->GetAbilitySystemComponent());
		RefreshDisplay();
	}

	if (PoiseBar && bPoiseBreakRefillAnimation && PoiseBar->GetVisibility() != ESlateVisibility::Collapsed)
	{
		PoiseBar->SetPercent(GetDisplayedPoisePercent());
	}
}

void UCEnemyHealthBarWidget::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	RefreshDisplay();
}

void UCEnemyHealthBarWidget::OnMaxHealthChanged(const FOnAttributeChangeData& Data)
{
	RefreshDisplay();
}

void UCEnemyHealthBarWidget::OnPoiseChanged(const FOnAttributeChangeData& Data)
{
	RefreshDisplay();
}

void UCEnemyHealthBarWidget::OnMaxPoiseChanged(const FOnAttributeChangeData& Data)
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

	// 韧性条（可选控件，仅摆放了 PoiseBar 的 WBP 生效，如 HUD Boss 血条）：
	// 内部为削韧累加值（0=满韧，Max=破韧），显示取反 = 1 - Poise/MaxPoise 的满条削减；
	// MaxPoise 未配置（<=0）整条隐藏——头顶血条不摆该控件则完全不受影响
	if (PoiseBar)
	{
		const UAbilitySystemComponent* ASC = BoundASC.Get();
		const float MaxPoise = ASC ? ASC->GetNumericAttribute(UCBaseAttributeSet::GetMaxPoiseAttribute()) : 0.0f;
		if (MaxPoise > 0.0f)
		{
			PoiseBar->SetPercent(GetDisplayedPoisePercent());
			PoiseBar->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			PoiseBar->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	// 死亡（或血量归零）自动隐藏，复活回血后恢复显示；
	// 无宿主敌人（InitFromASC 直接绑 ASC 的 HUD 血条）时退化为纯血量判定
	if (bHideWhenDead)
	{
		const bool bDead = OwnerEnemy.IsValid()
			? (!OwnerEnemy->GetAlive() || Percent <= 0.0f)
			: (Percent <= 0.0f);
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

float UCEnemyHealthBarWidget::GetPoisePercent() const
{
	const UAbilitySystemComponent* ASC = BoundASC.Get();
	if (!ASC) return 0.0f;

	const float MaxPoise = ASC->GetNumericAttribute(UCBaseAttributeSet::GetMaxPoiseAttribute());
	if (MaxPoise <= 0.0f) return 0.0f;

	// 内部为削韧累加值（0=满韧，MaxPoise=破韧），显示取反为剩余韧性
	const float Poise = ASC->GetNumericAttribute(UCBaseAttributeSet::GetPoiseAttribute());
	return FMath::Clamp(1.0f - Poise / MaxPoise, 0.0f, 1.0f);
}

float UCEnemyHealthBarWidget::GetDisplayedPoisePercent() const
{
	if (bPoiseBreakRefillAnimation)
	{
		const UAbilitySystemComponent* ASC = BoundASC.Get();
		const ACBaseCharacter* Avatar = ASC ? Cast<ACBaseCharacter>(ASC->GetAvatarActor()) : nullptr;
		if (Avatar)
		{
			const float RefillProgress = Avatar->GetKnockdownPresentationProgress();
			if (RefillProgress >= 0.0f)
			{
				return RefillProgress;
			}
		}
	}

	return GetPoisePercent();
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
	PoiseChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UCBaseAttributeSet::GetPoiseAttribute())
		.AddUObject(this, &UCEnemyHealthBarWidget::OnPoiseChanged);
	MaxPoiseChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UCBaseAttributeSet::GetMaxPoiseAttribute())
		.AddUObject(this, &UCEnemyHealthBarWidget::OnMaxPoiseChanged);
}

void UCEnemyHealthBarWidget::UnbindFromASC()
{
	if (UAbilitySystemComponent* ASC = BoundASC.Get())
	{
		ASC->GetGameplayAttributeValueChangeDelegate(UCBaseAttributeSet::GetHealthAttribute()).Remove(HealthChangedHandle);
		ASC->GetGameplayAttributeValueChangeDelegate(UCBaseAttributeSet::GetMaxHealthAttribute()).Remove(MaxHealthChangedHandle);
		ASC->GetGameplayAttributeValueChangeDelegate(UCBaseAttributeSet::GetPoiseAttribute()).Remove(PoiseChangedHandle);
		ASC->GetGameplayAttributeValueChangeDelegate(UCBaseAttributeSet::GetMaxPoiseAttribute()).Remove(MaxPoiseChangedHandle);
	}
	BoundASC = nullptr;
}

#undef LOCTEXT_NAMESPACE
