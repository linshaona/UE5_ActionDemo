// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "CGC_Death.generated.h"

class UAnimMontage;

/**
 * 死亡表现 GameplayCue Notify (服务器派发一次，全端各自本地播放死亡蒙太奇并按时长进入布娃娃)
 * 响应标签: GameplayCue.Combat.Dead（由 ACBaseCharacter::DeathCueTag 按角色类型路由子标签）
 * 参数约定:
 * - RawMagnitude: 0 = 普通死亡(Normal), >=1 = 大击杀死亡(Large)
 * - NormalizedMagnitude: >0 = 蒙太奇结束后开启布娃娃（勾选 bDestroyAfterDeath 时忽略，敌人流程为蒙太奇→销毁）
 */
UCLASS()
class ACTIONDEMO_API UCGC_Death : public UGameplayCueNotify_Static
{
	GENERATED_BODY()

public:
	UCGC_Death();

	virtual bool OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;

protected:
	/** 普通死亡蒙太奇 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death")
	TObjectPtr<UAnimMontage> NormalDeathMontage;

	/** 强力/重击/击飞致死的大击杀死亡蒙太奇 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death")
	TObjectPtr<UAnimMontage> LargeDeathMontage;

	/** 蒙太奇播完后销毁角色（敌人尸体清理用；玩家死亡保留尸体走复活流程，不勾选）。
	 *  勾选后跳过布娃娃：敌人流程 = 播放死亡蒙太奇 → 销毁 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death")
	bool bDestroyAfterDeath = false;

	/** 销毁前额外停留时间（秒，自蒙太奇结束起算；可配合溶解等收尾表现） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death", meta = (EditCondition = "bDestroyAfterDeath"))
	float DestroyDelay = 0.0f;

	/**
	 * 解析死亡蒙太奇（直接读取蓝图内配置的蒙太奇属性，缺失时告警）
	 */
	UAnimMontage* ResolveDeathMontage(bool bLargeDeath) const;
};
