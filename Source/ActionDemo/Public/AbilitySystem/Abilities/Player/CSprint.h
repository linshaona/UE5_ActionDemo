// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/CBaseAbility.h"
#include "ActiveGameplayEffectHandle.h"
#include "CSprint.generated.h"

class UAbilityTask_WaitGameplayEvent;
class UGameplayEffect;
struct FOnAttributeChangeData;

/**
 * 冲刺 Gameplay Ability (CSprint)
 *
 * 机制：
 *  1. 激活时通过 CharacterMovementComponent 开启冲刺逻辑 (SetWantsToSprint(true))。
 *  2. 自动获得 Action.State.Sprinting 标签（通过 ActivationOwnedTags），自动抑制体力自然恢复。
 *  3. 可选应用持续消耗体力的 GameplayEffect (StaminaCostGEClass)。
 *  4. 监听 Input.State.Complete 事件结束冲刺，或者体力耗尽/受击/闪避被打断时自动恢复。
 */
UCLASS()
class ACTIONDEMO_API UCSprint : public UCBaseAbility
{
	GENERATED_BODY()

public:
	UCSprint();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	/** 冲刺期间持续消耗体力的 GameplayEffect（周期性/持续性消耗，可为空） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sprint|Cost")
	TSubclassOf<UGameplayEffect> StaminaCostGEClass;

	/** 监听松开冲刺按键的事件回调 */
	UFUNCTION()
	void OnSprintInputCompleted(FGameplayEventData Payload);

	/** 监听体力属性变化的回调（不加 UFUNCTION，直接供 ASC 内部原生委托绑定） */
	void OnStaminaChanged(const FOnAttributeChangeData& ChangeData);

private:
	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> WaitInputCompleteTask;

	FDelegateHandle StaminaChangedDelegateHandle;

	FActiveGameplayEffectHandle CostGEHandle;
};
