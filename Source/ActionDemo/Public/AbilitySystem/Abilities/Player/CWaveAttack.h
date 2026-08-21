// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/CBaseAbility.h"
#include "CWaveAttack.generated.h"

class UCCombatComponent;
/**
 * 
 */
UCLASS()
class ACTIONDEMO_API UCWaveAttack : public UCBaseAbility
{
	GENERATED_BODY()
public:	
	UCWaveAttack();
	
protected:
	
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UAnimMontage>WaveAttackMontage;
	
private:
	
	TObjectPtr<UCCombatComponent>CombatComp;
};
