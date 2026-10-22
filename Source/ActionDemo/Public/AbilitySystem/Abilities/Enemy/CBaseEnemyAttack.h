// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/CBaseAbility.h"
#include "CBaseEnemyAttack.generated.h"

/**
 * 敌人攻击类 GA 公共基类：攻击互斥闸（2026-10-22）
 *
 * 问题：敌人/Boss 携带多个攻击 GA，短时间连续触发两个时，上一个 GA（蒙太奇 +
 * Attacking 标签）尚未结束，第二个 GA 的激活无任何拦截 → 直接并行激活，两套攻击
 * 蒙太奇与结算管线叠放（动画互相打断、伤害窗口错乱）。
 *
 * 解法（玩家侧靠 UCCombatComponent 的预输入缓存避免重叠激活；敌人侧没有输入层，
 * 互斥闸做在 GA 本体，所有敌人攻击 GA 收敛继承本类）：
 * 1. ActivationOwnedTags += State.Attacking —— 攻击激活期间持有（原三个根类各自
 *    ctor 重复添加，上收至本基类，语义唯一化）；
 * 2. ActivationBlockedTags += State.Attacking —— ASC 已有 Attacking（上一攻击未完）
 *    时拒绝激活：不同攻击 GA 之间、同一 GA 重触发一律不通过，由 BT 稍后重试；
 * 3. CanActivateAbility 硬闸兜底 —— ActivationBlockedTags 是 EditDefaultsOnly 容器，
 *    BP 子类在编辑器里动过它会整体覆盖 C++ ctor 默认值（Status.Dead 踩坑同源），
 *    容器层失效时代码路径硬闸仍然生效。
 *
 * 取消链路不受影响：HitReact/Dead 经 CancelAbilitiesWithTag(Attacking) 取消当前
 * 攻击时，标签随 EndAbility 摘除，后续攻击即可正常激活。
 *
 * 例外提示：若某个攻击 GA 需要的是"打断替换"而非"被拒绝"（如霸体转阶段强切招），
 * 不要绕过本闸——在子类按需扩展显式开关（先取消旧攻击再激活新的）。
 */
UCLASS()
class ACTIONDEMO_API UCBaseEnemyAttack : public UCBaseAbility
{
	GENERATED_BODY()

protected:
	UCBaseEnemyAttack();

	// 攻击互斥硬闸：Attacking 标签存续期间拒绝一切激活（不依赖 ActivationBlockedTags 容器数据）
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
	                                const FGameplayAbilityActorInfo* ActorInfo,
	                                const FGameplayTagContainer* SourceTags = nullptr,
	                                const FGameplayTagContainer* TargetTags = nullptr,
	                                FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
};
