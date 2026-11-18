// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "CGC_Knockdown.generated.h"

class UAnimMontage;
class UMaterialInterface;
class UNiagaraSystem;
class USoundBase;
class UCameraShakeBase;

/**
 * 破韧倒地表现 GameplayCue Notify（全端本地：移动锁 + 倒地蒙太奇 + 定时跳 End 段起身）
 *
 * 服务器逻辑（Knockdown 锁 GE / 韧性复位 / 解锁）由 GA_PoiseBreak 权威处理，本 cue 只负责各端表现自治。
 * 每角色类型一张本类资产（GC_Combat_Knockdown_Player / GC_Combat_Knockdown_Enemy / 未来的 Boss），
 * 各自配置该类型的倒地蒙太奇；GA_PoiseBreak 按 ACBaseCharacter::KnockdownCueTag 派发对应 cue，
 * 倒地时长（GA 的服务器权威配置）随 cue 参数 NormalizedMagnitude 下发，参数缺失时用本资产的
 * FallbackDuration 兜底。
 *
 * 流程：OnExecute 调 ACBaseCharacter::BeginKnockdownPresentation → 锁移动 + 播倒地蒙太奇
 *       （Start→Loop 与 Loop→Loop 自循环衔接配置在蒙太奇资产内，覆盖任意倒地时长，约定同击飞 Loop 段）→
 *       各端本地定时器到期跳蒙太奇 End 段起身（起身动画即倒地蒙太奇的 End 段，无独立起身蒙太奇）并解除移动锁。
 *       死亡/复活边沿的清理由 ACBaseCharacter::OnHealthChanged 统一处理，不依赖本 cue
 */
UCLASS()
class ACTIONDEMO_API UCGC_Knockdown : public UGameplayCueNotify_Static
{
	GENERATED_BODY()

public:
	virtual bool OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;

protected:
	/** 本类型角色的倒地蒙太奇（Loop 段自循环覆盖任意倒地时长；End 段即起身动画） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Knockdown")
	TObjectPtr<UAnimMontage> KnockdownMontage;

	/** 无倒地蒙太奇时的轮廓兜底表现（Overlay 材质，倒地期间罩彩色轮廓，起身/死亡/复活边沿清除）。
	 *  暂缺该类型倒地动画的类型（如 Area1 Boss）先用彩色轮廓代替；动画到位后配 KnockdownMontage 即自动停用（蒙太奇优先） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Knockdown")
	TObjectPtr<UMaterialInterface> OutlineOverlay;

	/** 倒地时长兜底（仅 cue 参数缺失时使用；正常流程服务器 GA 随参数下发权威值） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Knockdown", meta = (ForceUnits = "s"))
	float FallbackDuration = 2.5f;

	/** 破韧倒地瞬间生成的爆发特效（可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Knockdown|VFX")
	TObjectPtr<UNiagaraSystem> KnockdownVFX;

	/** 破韧特效挂载骨骼/插槽名（为空则取角色世界位置） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Knockdown|VFX")
	FName KnockdownVFXSocket = NAME_None;

	/** 破韧特效世界偏移 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Knockdown|VFX")
	FVector KnockdownVFXOffset = FVector::ZeroVector;

	/** 破韧特效缩放 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Knockdown|VFX")
	FVector KnockdownVFXScale = FVector(1.0f);

	/** 破韧倒地音效（可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Knockdown|SFX")
	TObjectPtr<USoundBase> KnockdownSound;

	/** 破韧瞬间相机震动（按距离向世界内玩家广播，可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Knockdown|Camera")
	TSubclassOf<UCameraShakeBase> KnockdownCameraShake;

	/** 破韧相机震动外半径 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Knockdown|Camera", meta = (ClampMin = "0.0"))
	float KnockdownShakeOuterRadius = 1500.0f;
};
