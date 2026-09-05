// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/CBaseAbility.h"
#include "CJump.generated.h"

/**
 * 
 */
UCLASS()
class ACTIONDEMO_API UCJump : public UCBaseAbility
{
	GENERATED_BODY()
public:

	UCJump();
protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	// 覆写 EndAbility 解绑 LandedDelegate：技能被取消（如死亡 CancelAllAbilities）而角色未落地时，
	// 残留的绑定会在稍后落地时回调已结束的技能实例；重复激活时 AddDynamic 还会叠加绑定
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	UFUNCTION()
	void OnLanded(const FHitResult& Hit);
};
