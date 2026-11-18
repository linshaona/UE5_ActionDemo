// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "CPerfectDodge.generated.h"

class UNiagaraSystem;
class USoundBase;

/**
 * 完美闪避表现 GameplayCue Notify (全端同步跳转蒙太奇至 P_ Section，闪避者本机镜头拉近)
 * 响应标签: GameplayCue.Combat.PerfectDodge
 */
UCLASS()
class ACTIONDEMO_API UCPerfectDodge : public UGameplayCueNotify_Static
{
	GENERATED_BODY()

public:
	UCPerfectDodge();

	/**
	 * 当 GameplayCue 被执行时调用 (在所有客户端本地与服务器触发)
	 */
	virtual bool OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;

protected:
	/** 完美闪避触发瞬间播放的闪光/残影粒子特效（可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "PerfectDodge|VFX")
	TObjectPtr<UNiagaraSystem> PerfectDodgeVFX;

	/** 特效生成骨骼/插槽名（如 spine_03；为空则取角色世界位置） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "PerfectDodge|VFX")
	FName VFXSocketName = FName("spine_03");

	/** 特效位置偏移 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "PerfectDodge|VFX")
	FVector VFXOffset = FVector::ZeroVector;

	/** 是否挂载跟随角色运动（false = 留在闪避起始原地形成残影感；true = 挂在骨骼上跟随） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "PerfectDodge|VFX")
	bool bAttachVFXToCharacter = false;

	/** 完美闪避触发音效（可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "PerfectDodge|SFX")
	TObjectPtr<USoundBase> PerfectDodgeSound;
};
