// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/CBaseAbility.h"
#include "CDead.generated.h"

/**
 * 死亡技能 (Gameplay Ability) —— 纯逻辑层
 * - 赋予 Status.Dead 状态标签：锁死移动(MOVE_None)、阻断所有技能(基类 ActivationBlockedTags)，
 *   但保留玩家鼠标视角控制（死亡镜头）
 * - 服务器权威触发 (ServerInitiated)：属性集结算血量归零后派发 Event.Combat.Dead 事件激活，
 *   激活后自动镜像到 Owning Client 同步状态逻辑
 * - 表现层（死亡蒙太奇 + 布娃娃）交由 GameplayCue(GameplayCue.Combat.Dead) 全端本地执行：
 *   CueParams.RawMagnitude 编码死亡类型(0=普通/1=大击杀)，NormalizedMagnitude>0 表示进布娃娃
 */
UCLASS()
class ACTIONDEMO_API UCDead : public UCBaseAbility
{
	GENERATED_BODY()

public:
	UCDead();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/** 是否在死亡时开启布娃娃系统 (经 CueParams.NormalizedMagnitude 同步给全端表现层) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death|Physics")
	bool bEnableRagdollOnDeath = true;

	/** 禁用角色输入与移动 */
	virtual void DisableCharacterInput();
};
