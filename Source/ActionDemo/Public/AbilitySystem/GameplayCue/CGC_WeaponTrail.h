// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "CGC_WeaponTrail.generated.h"

class UNiagaraSystem;

/**
 * 武器剑气拖尾 GameplayCue Notify (持续型)
 * 响应标签: GameplayCue.Combat.WeaponTrail
 *
 * 由 ANS_AttackTraceWindow 驱动：攻击判定窗口开始时 AddGameplayCue、结束时 RemoveGameplayCue，
 * - WhileActive:   定位角色挂载的武器 Actor，将拖尾 Niagara 特效挂载到武器上开始播放
 * - OnRemove:      停止发射，残余粒子自然消亡后由 bAutoDestroy 自动回收组件
 */
UCLASS()
class ACTIONDEMO_API UCGC_WeaponTrail : public UGameplayCueNotify_Static
{
	GENERATED_BODY()

public:
	UCGC_WeaponTrail();

	/** GameplayCue 添加时调用 (持续型表现入口) */
	virtual bool WhileActive_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;

	/** GameplayCue 移除时调用 (停止并回收拖尾特效) */
	virtual bool OnRemove_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;

protected:
	/** 拖尾剑气 Niagara 特效资产 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "WeaponTrail|VFX")
	TObjectPtr<UNiagaraSystem> TrailVFX = nullptr;

	/** 手动指定的武器 Actor 类型 (如 BP_Sword；为空则取角色身上第一个挂载的 Actor) */
	UPROPERTY(EditDefaultsOnly, Category = "WeaponTrail|Weapon")
	TSubclassOf<AActor> WeaponActorClass = nullptr;

	/** 拖尾挂载插槽名 (如武器刀尖 End；会自动在武器各组件中定位持有该 Socket 的组件；None 表示挂到武器 RootComponent 原点) */
	UPROPERTY(EditDefaultsOnly, Category = "WeaponTrail|Weapon")
	FName AttachSocketName = NAME_None;

	/** 挂载位置偏移 (挂载点局部空间) */
	UPROPERTY(EditDefaultsOnly, Category = "WeaponTrail|VFX")
	FVector LocationOffset = FVector::ZeroVector;

	/** 挂载旋转偏移 */
	UPROPERTY(EditDefaultsOnly, Category = "WeaponTrail|VFX")
	FRotator RotationOffset = FRotator::ZeroRotator;

	/** 拖尾整体缩放 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "WeaponTrail|VFX", meta = (ClampMin = "0.01"))
	float TrailScale = 1.0f;

	/**
	 * 解析目标角色身上的武器 Actor 虚函数，支持子类/蓝图覆盖扩展
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "WeaponTrail")
	AActor* ResolveWeaponActor(AActor* TargetActor) const;
	virtual AActor* ResolveWeaponActor_Implementation(AActor* TargetActor) const;
};
