// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectExecutionCalculation.h"
#include "CDamageExecutionCalculation.generated.h"

/**
 * 通用伤害结算 ExecutionCalculation (Damage Calculation Core)
 * 统一捕获 Source 属性、Target 防御力，结合 SetByCaller 动态动作值与蓄力倍率计算最终伤害
 */
UCLASS()
class ACTIONDEMO_API UCDamageExecutionCalculation : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:
	UCDamageExecutionCalculation();

	virtual void Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams,
	                                    FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const override;
};
