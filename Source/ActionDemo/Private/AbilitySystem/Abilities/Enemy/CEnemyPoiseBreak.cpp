// make by linshao

#include "AbilitySystem/Abilities/Enemy/CEnemyPoiseBreak.h"

#include "Character/CBaseEnemyCharacter.h"

UCEnemyPoiseBreak::UCEnemyPoiseBreak()
	: Super()
{
	// 敌人特化配置：当前与基类一致（KnockdownDuration=2.5s 继承）。
	// Boss 若要更长倒地，在 GA_PoiseBreak_Enemy 蓄产的 KnockdownDuration 单独调，不改 C++。
}

void UCEnemyPoiseBreak::OnKnockdownStarted(ACBaseCharacter* Avatar)
{
	// 敌人特化：冻结 BT Brain + AI 移动（MOVE_None），倒地期间彻底静止
	if (ACBaseEnemyCharacter* Enemy = Cast<ACBaseEnemyCharacter>(Avatar))
	{
		Enemy->SetBrainPaused(true);
	}
}

void UCEnemyPoiseBreak::OnKnockdownEnded(ACBaseCharacter* Avatar)
{
	// 恢复守卫在 SetBrainPaused 内部（存活 + 非待战才重启 Brain）；死亡边沿直接调也安全
	if (ACBaseEnemyCharacter* Enemy = Cast<ACBaseEnemyCharacter>(Avatar))
	{
		Enemy->SetBrainPaused(false);
	}
}
