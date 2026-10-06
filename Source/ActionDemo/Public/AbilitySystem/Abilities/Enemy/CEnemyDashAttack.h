// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/Enemy/CEnemyNormalAttack.h"
#include "CEnemyDashAttack.generated.h"

/**
 * 敌人突进攻击：在普攻（蒙太奇播放+命中结算）之上叠加一次弹道突进。
 * 激活瞬间取最近玩家位置为目标，用 SuggestProjectileVelocity_CustomArc 解算初速度并
 * LaunchCharacter 扑过去（XY/Z 全覆盖）——目标中途移动不跟踪，飞行时长由弧线数学决定。
 * 蒙太奇本体无需 root motion。距离门禁/落点回收等战术决策由后续行为树负责，GA 内不做。
 */
UCLASS()
class ACTIONDEMO_API UCEnemyDashAttack : public UCEnemyNormalAttack
{
	GENERATED_BODY()

public:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	                             const FGameplayAbilityActorInfo* ActorInfo,
	                             const FGameplayAbilityActivationInfo ActivationInfo,
	                             const FGameplayEventData* TriggerEventData) override;

protected:

	/** 解析突进目标：取最近玩家（即发动 GA 时的玩家位置；接 AI 黑板目标后在此替换） */
	AActor* ResolveDashTarget(const FGameplayAbilityActorInfo* ActorInfo) const;

public:
	/** 弹道弧度参数（0=贴地直线，1=高抛；越大弧顶越高、滞空越久） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Dash", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DashArcParam = 0.5f;
};
