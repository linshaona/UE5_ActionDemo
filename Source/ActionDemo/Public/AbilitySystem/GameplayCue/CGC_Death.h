// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "CGC_Death.generated.h"

class UAnimMontage;
class UNiagaraSystem;
class USoundBase;

/**
 * 死亡表现 GameplayCue Notify (服务器派发一次，全端各自本地播放死亡蒙太奇并按时长进入布娃娃)
 * 响应标签: GameplayCue.Combat.Dead（由 ACBaseCharacter::DeathCueTag 按角色类型路由子标签）
 * 参数约定:
 * - RawMagnitude: 0 = 普通死亡(Normal), >=1 = 大击杀死亡(Large)
 * - NormalizedMagnitude: >0 = 蒙太奇结束后开启布娃娃（勾选 bDestroyAfterDeath 时忽略，敌人流程为蒙太奇 90%→销毁）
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

	/** 销毁前额外停留时间（秒，自销毁比例点起算；可配合溶解等收尾表现） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death", meta = (EditCondition = "bDestroyAfterDeath"))
	float DestroyDelay = 0.0f;

	/** 销毁时机 = 蒙太奇播放进度比例（0.9 = 播到 90% 即销毁；蒙太奇尾段常是落地回稳帧，
	 *  满长播完 Mesh 会 blend 回站立 Idle（AnimBP 无死亡态），提前销毁切掉尾段观感更好） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death",
		meta = (EditCondition = "bDestroyAfterDeath", ClampMin = "0.05", ClampMax = "1.0"))
	float DestroyAtMontageRatio = 0.9f;

	/** 死亡触发瞬间播放的爆发特效（可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death|VFX")
	TObjectPtr<UNiagaraSystem> DeathVFX;

	/** 死亡爆发特效骨骼/插槽名（为空则取角色世界位置） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death|VFX")
	FName DeathVFXSocket = NAME_None;

	/** 死亡爆发特效世界偏移 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death|VFX")
	FVector DeathVFXOffset = FVector::ZeroVector;

	/** 尸体销毁收尾瞬间在世界空间爆散的消散特效（消除 Destroy 闪没感，仅勾选 bDestroyAfterDeath 时生效） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death|VFX", meta = (EditCondition = "bDestroyAfterDeath"))
	TObjectPtr<UNiagaraSystem> CorpseDissolveVFX;

	/** 死亡音效（可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death|SFX")
	TObjectPtr<USoundBase> DeathSound;

	/**
	 * 解析死亡蒙太奇（直接读取蓝图内配置的蒙太奇属性，缺失时告警）
	 */
	UAnimMontage* ResolveDeathMontage(bool bLargeDeath) const;
};
