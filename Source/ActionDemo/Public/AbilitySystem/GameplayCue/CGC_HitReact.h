// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "Damage/CDamageTypes.h"
#include "CGC_HitReact.generated.h"

class UAnimMontage;
class ACharacter;

enum class ECustomDirection : uint8;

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

	/** 空中受击动画蒙太奇 (滞空受击用, 按受击方向跳 Section, Section 命名约定与地面蒙太奇一致) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HitReact|Air")
	TObjectPtr<UAnimMontage> AirHitMontage;

	/**
	 * 滞空受击表现: 按受击方向跳空中蒙太奇 Section
	 * @return true 表示已播放 (调用方跳过地面受击蒙太奇); false 表示未配置 (回退地面蒙太奇)
	 */
	bool PlayAirHitReact(ACharacter* TargetCharacter, ECustomDirection HitDirection) const;
};
