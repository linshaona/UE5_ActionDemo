// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/GameplayCue/CGC_BaseHitReact.h"
#include "CGC_PlayerHitReact.generated.h"

class UAnimMontage;
class ACharacter;

/**
 * 玩家受击表现 GameplayCue Notify (GC_Combat_HitReact_Player 资产类)
 * 继承基类的地面受击跳段 / 击飞让位 / HitStop 逻辑, 额外承担玩家独有的滞空受击表现
 */
UCLASS()
class ACTIONDEMO_API UCGC_PlayerHitReact : public UCGC_BaseHitReact
{
	GENERATED_BODY()

protected:
	/** 空中受击动画蒙太奇 (滞空受击用, 按受击方向跳 Section, Section 命名约定与地面蒙太奇一致) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HitReact|Air")
	TObjectPtr<UAnimMontage> AirHitMontage;

	/** 滞空受击表现: 按受击方向跳空中蒙太奇 Section (基类钩子覆盖) */
	virtual bool PlayAirHitReact(ACharacter* TargetCharacter, FName DirectionSectionName) const override;
};
