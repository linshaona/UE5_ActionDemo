// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/CBasePoiseBreak.h"
#include "CEnemyPoiseBreak.generated.h"

class ACBaseCharacter;

/**
 * 敌人/Boss 破韧倒地 GA（2026-11-17 拆分：玩家与敌人分流，本类承载敌人特化）
 *
 * 敌人差异（OnKnockdownStarted/Ended 钩子）：
 * - 冻结/恢复 BT Brain + AI 移动（SetBrainPaused）：SetIgnoreMoveInput 挡不住 AI 的
 *   RequestDirectMove（PathFollowing 绕过输入栈直改速度），破韧倒地须在 Brain/MovementMode
 *   层停——复用 SetAwaitBattle 的同款三段式（StopLogic + MOVE_None），状态位独立互不干扰
 * - Boss 倒地时长可在 GA 蓄产（GA_PoiseBreak_Enemy）的 KnockdownDuration 单独调
 */
UCLASS()
class ACTIONDEMO_API UCEnemyPoiseBreak : public UCBasePoiseBreak
{
	GENERATED_BODY()

public:
	UCEnemyPoiseBreak();

protected:
	virtual void OnKnockdownStarted(ACBaseCharacter* Avatar) override;
	virtual void OnKnockdownEnded(ACBaseCharacter* Avatar) override;
};
