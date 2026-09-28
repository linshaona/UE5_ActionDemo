// make by linshao

#include "Character/CBossEnemy.h"

#include "AbilitySystem/CBaseAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "GameplayTags/Tags.h"

ACBossEnemy::ACBossEnemy()
{
	// Boss 默认不显示头顶血条：血条与名字走 HUD 底部的 UCBossHealthBarWidget（三种模式通用）
	bShowOverheadHealthBar = false;

	// 受击表现路由：Boss 骨骼独立（Boris），在 Enemy 下按区域细分标签并覆写基类默认的
	// Enemy 子标签——否则会命中 GC_HitReact_NormalEnemy，普通敌人（小人骨骼）的蒙太奇
	// 在 Boris 骨架上无法驱动，Boss 受击表现为无动画
	HitReactCueTag = CTags::GameplayCue::Combat::HitReactEnemyArea1Boss;

	// 击飞/破韧倒地表现路由：同受击，Boss 骨骼独立，覆写为 Boss 子标签——否则命中
	// GC_Combat_Knockup_Enemy / GC_Combat_Knockdown_Enemy，其中配置的小人骨骼蒙太奇
	// 在 Boris 骨架上无法驱动，Boss 击飞/倒地表现为无动画
	KnockupCueTag = CTags::GameplayCue::Combat::KnockupEnemyArea1Boss;
	KnockdownCueTag = CTags::GameplayCue::Combat::KnockdownEnemyArea1Boss;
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
