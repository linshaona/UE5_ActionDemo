// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "CGC_Revive.generated.h"

class UNiagaraSystem;
class USoundBase;

/**
 * 复活表现 GameplayCue Notify（服务器派发一次，全端各自本地退出布娃娃并播放起身蒙太奇）
 * 响应标签: GameplayCue.Combat.Revive
 * 与 CGC_Death 对称：逻辑在 C++，GC_Combat_Revive 蓝图只携带标签配置；
 * 蒙太奇资产读角色蓝图配置的 GetupMontage（PresentRevive），cue 上不重复配置
 */
UCLASS()
class ACTIONDEMO_API UCGC_Revive : public UGameplayCueNotify_Static
{
	GENERATED_BODY()

public:
	virtual bool OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;

protected:
	/** 复活瞬间在角色脚下/周身生成的复苏特效（可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Revive|VFX")
	TObjectPtr<UNiagaraSystem> ReviveVFX;

	/** 复活特效位置偏移 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Revive|VFX")
	FVector ReviveVFXOffset = FVector::ZeroVector;

	/** 复活音效（可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Revive|SFX")
	TObjectPtr<USoundBase> ReviveSound;
};
