// make by linshao

#include "Character/CBossEnemy.h"

#include "AbilitySystem/CBaseAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Components/CBossMovementComponent.h"
#include "Components/CThreatComponent.h"
#include "GameplayTags/Tags.h"

ACBossEnemy::ACBossEnemy(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UCBossMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	// Boss 默认不显示头顶血条：血条与名字走 HUD 底部的 UCBossHealthBarWidget（三种模式通用）
	bShowOverheadHealthBar = false;

	// Boss 出招默认伪霸体（2026-10-25 用户裁决）：攻击期间受击不打断（伤害库跳过取消，表现走叠加
	// flinch），仅攻击蒙太奇前摇的可打断窗口（UCInterruptibleWindow → Window.Interruptible）内可被打断；
	// 真击飞与致死一击不受保护。各攻击蒙太奇资产按招式摆放窗口
	bAttackHitArmor = true;

	// Boss 目标选择启用威胁档（伤害仇恨，2026-10-25）：威胁组件恒记录（伤害库写入），
	// 此开关让 BT Service 的 UpdateTargetInfo 按威胁最高者选目标（带滞回防抖），
	// 失败回落感知/最近玩家档；普通敌人不启此开关保持无目标节奏化攻击
	if (UCThreatComponent* BossThreatComp = GetThreatComponent())
	{
		BossThreatComp->bThreatTargetingEnabled = true;
	}

	// 受击表现路由：Boss 骨骼独立（Boris），在 Enemy 下按区域细分标签并覆写基类默认的
	// Enemy 子标签——否则会命中 GC_HitReact_NormalEnemy，普通敌人（小人骨骼）的蒙太奇
	// 在 Boris 骨架上无法驱动，Boss 受击表现为无动画
	HitReactCueTag = CTags::GameplayCue::Combat::HitReactEnemyArea1Boss;

	// 击飞/破韧倒地表现路由：同受击，Boss 骨骼独立，覆写为 Boss 子标签——否则命中
	// GC_Combat_Knockup_Enemy / GC_Combat_Knockdown_Enemy，其中配置的小人骨骼蒙太奇
	// 在 Boris 骨架上无法驱动，Boss 击飞/倒地表现为无动画
	KnockupCueTag = CTags::GameplayCue::Combat::KnockupEnemyArea1Boss;
	KnockdownCueTag = CTags::GameplayCue::Combat::KnockdownEnemyArea1Boss;

	// 死亡表现路由：同受击，Boss 骨骼独立，覆写为 Boss 子标签——否则命中玩家 GC_Death，
	// 其中配置的玩家死亡蒙太奇在 Boris 骨架上无法驱动
	DeathCueTag = CTags::GameplayCue::Combat::DeadEnemyArea1Boss;
}

void ACBossEnemy::BeginPlay()
{
	Super::BeginPlay();

	// Boss 默认免疫击飞：伤害库击飞分支按 Abilities.State.KnockupImmune 拦截（击飞位移/技能锁 GE/击飞 Cue
	// 全部跳过，空中 Heavy 不升级，受击表现退化为 Heavy 级），伤害与削韧照常结算。
	// loose tag 不复制：免疫判定在伤害库于服务端与攻击方预测端都会执行，故不加 authority 门、
	// 各端本地各挂一次保证判定一致。类级常量、全程免疫；未来若要阶段化开关改用 GE 承载
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->AddLooseGameplayTag(CTags::Abilities::State::KnockupImmune);
	}
}

void ACBossEnemy::ApplyPlayerCountScaling(ACBaseEnemyCharacter* Boss, int32 NumPlayers, float PerExtraPlayerHealthScale, float TotalHealthMul)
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

	// N 人 = 基础 × (1 + (N-1) × 每人加成) × 总倍率（多 Boss 编队整体下调），最少保持基础值（单人可玩）
	const float Scale = (1.0f + static_cast<float>(FMath::Max(0, NumPlayers - 1)) * FMath::Max(0.0f, PerExtraPlayerHealthScale))
		* FMath::Max(0.0f, TotalHealthMul);
	const float NewMaxHealth = BaseAS->GetMaxHealth() * Scale;

	ASC->SetNumericAttributeBase(UCBaseAttributeSet::GetMaxHealthAttribute(), NewMaxHealth);
	ASC->SetNumericAttributeBase(UCBaseAttributeSet::GetHealthAttribute(), NewMaxHealth);

	UE_LOG(LogTemp, Display, TEXT("[Boss] 属性缩放：人数 %d，血量 × %.2f（含编队修正）→ %.0f"), NumPlayers, Scale, NewMaxHealth);
}
