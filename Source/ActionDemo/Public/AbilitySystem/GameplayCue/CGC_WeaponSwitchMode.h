// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "CGC_WeaponSwitchMode.generated.h"

class UNiagaraSystem;
class USoundBase;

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

protected:
	/** 按架势索引配置的切刀闪光粒子（0=A, 1=B, 2=C；仅配第 0 项时所有架势共用） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SwitchMode|VFX")
	TArray<TObjectPtr<UNiagaraSystem>> ModeSwitchVFX;

	/** 武器网格上的挂载插槽（为空则挂在武器根点） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SwitchMode|VFX")
	FName WeaponVFXSocket = NAME_None;

	/** 切刀特效持续发射时长（秒）：>0 时到点自动停止发射并平滑消散（适配循环型光球粒子）；<=0 时由粒子自身生命周期结束 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SwitchMode|VFX", meta = (ClampMin = "0.0", ForceUnits = "s"))
	float SwitchVFXDuration = 0.65f;

	/** 切刀音效（可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SwitchMode|SFX")
	TObjectPtr<USoundBase> SwitchSound;
};
