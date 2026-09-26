// make by linshao

#include "Character/CBossEnemy.h"

#include "AbilitySystem/CBaseAttributeSet.h"
#include "AbilitySystemComponent.h"

ACBossEnemy::ACBossEnemy()
{
	// Boss 默认不显示头顶血条：血条与名字走 HUD 底部的 UCBossHealthBarWidget（三种模式通用）
	bShowOverheadHealthBar = false;
}

void ACBossEnemy::ApplyPlayerCountScaling(ACBaseEnemyCharacter* Boss, int32 NumPlayers, float PerExtraPlayerHealthScale)
{
	if (!Boss || !Boss->HasAuthority() || NumPlayers <= 0)
	{
		return;
	}

	UAbilitySystemComponent* ASC = Boss->GetAbilitySystemComponent();
	UCBaseAttributeSet* BaseAS = Cast<UCBaseAttributeSet>(Boss->GetAttributeSet());
	if (!ASC || !BaseAS)
	{
		return;
	}

	// N 人 = 基础 × (1 + (N-1) × 每人加成)，最少保持基础值（单人可玩）
	const float Scale = 1.0f + static_cast<float>(FMath::Max(0, NumPlayers - 1)) * FMath::Max(0.0f, PerExtraPlayerHealthScale);
	const float NewMaxHealth = BaseAS->GetMaxHealth() * Scale;

	ASC->SetNumericAttributeBase(UCBaseAttributeSet::GetMaxHealthAttribute(), NewMaxHealth);
	ASC->SetNumericAttributeBase(UCBaseAttributeSet::GetHealthAttribute(), NewMaxHealth);

	UE_LOG(LogTemp, Display, TEXT("[Boss] 属性缩放：人数 %d，血量 × %.2f → %.0f"), NumPlayers, Scale, NewMaxHealth);
}
