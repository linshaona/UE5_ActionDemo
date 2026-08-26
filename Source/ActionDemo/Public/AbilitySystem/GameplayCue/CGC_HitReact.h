// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "Damage/CDamageTypes.h"
#include "CGC_HitReact.generated.h"

class UAnimMontage;

/**
 * 受击表现 GameplayCue Notify (全端同步播放受击动画、音效与受击反馈)
 * 响应标签: GameplayCue.Combat.HitReact
 */
UCLASS()
class ACTIONDEMO_API UCGC_HitReact : public UGameplayCueNotify_Static
{
	GENERATED_BODY()

public:
	UCGC_HitReact();

	/**
	 * 当 GameplayCue 被执行时调用 (在所有客户端本地与服务器触发)
	 */
	virtual bool OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;

protected:
	/** 默认受击动画蒙太奇 (轻/中受击, 4方向 Section: F_0, B_180, F_L_90, F_R_90) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HitReact")
	TObjectPtr<UAnimMontage> DefaultHitMontage;

	/** 重受击动画蒙太奇 (Heavy / 大退硬直, 4方向 Section: F_0, B_180, F_L_90, F_R_90) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HitReact")
	TObjectPtr<UAnimMontage> HeavyHitMontage;

	/**
	 * 解析受击蒙太奇虚函数，支持子类/蓝图覆盖扩展
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "HitReact")
	UAnimMontage* GetHitMontage(AActor* TargetActor, EHitReactionLevel ReactionLevel) const;
	virtual UAnimMontage* GetHitMontage_Implementation(AActor* TargetActor, EHitReactionLevel ReactionLevel) const;
};
