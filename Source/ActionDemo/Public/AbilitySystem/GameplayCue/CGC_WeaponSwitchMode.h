// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "CGC_WeaponSwitchMode.generated.h"

/**
 * 切换武器模式/架势表现 GameplayCue Notify (瞬间型)
 * 响应标签: GameplayCue.Combat.SwitchMode
 *
 * 通过 GAS 原生 GameplayCue 机制驱动：
 * - 自动在多端（Server, Autonomous Proxy, Simulated Proxy）网络同步执行
 * - 自动定位 Target（角色）身上挂载的 ACWeapon (或 ChildActorComponent 内部的武器) 并调用 SwitchModeColor
 */
UCLASS()
class ACTIONDEMO_API UCGC_WeaponSwitchMode : public UGameplayCueNotify_Static
{
	GENERATED_BODY()

public:
	UCGC_WeaponSwitchMode();

	/** GameplayCue 触发执行入口 */
	virtual bool OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;
};
