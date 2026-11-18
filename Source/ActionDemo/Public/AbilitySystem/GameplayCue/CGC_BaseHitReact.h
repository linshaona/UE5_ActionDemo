// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "Damage/CDamageTypes.h"
#include "CGC_BaseHitReact.generated.h"

class UAnimMontage;
class ACharacter;
class UNiagaraSystem;
class USoundBase;
class UCameraShakeBase;

enum class ECustomDirection : uint8;

/**
 * 受击表现 GameplayCue Notify 基类 (全端同步播放受击动画与受击反馈)
 * 共享逻辑: 死亡守卫 / 受击方向判定与蒙太奇跳段 / 击飞类等级让位 / HitStop
 * 每角色类型一张 cue 资产 (GC_Combat_HitReact_Player/Enemy), 由 ACBaseCharacter::HitReactCueTag 路由派发;
 * 玩家独有的滞空受击在 UCGC_PlayerHitReact 中, 基类通过 PlayAirHitReact 钩子放行 (默认不处理)
 */
UCLASS()
class ACTIONDEMO_API UCGC_BaseHitReact : public UGameplayCueNotify_Static
{
	GENERATED_BODY()

public:
	virtual bool OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;

protected:
	/** 默认受击动画蒙太奇 (轻/中受击, 4方向 Section: F_0, B_180, F_L_90, F_R_90) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HitReact")
	TObjectPtr<UAnimMontage> DefaultHitMontage;

	/** 重受击动画蒙太奇 (Heavy / 大退硬直, 4方向 Section: F_0, B_180, F_L_90, F_R_90) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HitReact")
	TObjectPtr<UAnimMontage> HeavyHitMontage;

	/** 轻/普通受击命中点特效（在 Parameters.Location 按法线朝向生成，可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HitReact|VFX")
	TObjectPtr<UNiagaraSystem> LightHitVFX;

	/** 重受击/击飞级受击命中点特效（为空时自动回退 LightHitVFX，可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HitReact|VFX")
	TObjectPtr<UNiagaraSystem> HeavyHitVFX;

	/** 受击命中特效缩放 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HitReact|VFX")
	FVector HitVFXScale = FVector(1.0f);

	/** 受击命中音效（可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HitReact|SFX")
	TObjectPtr<USoundBase> HitSound;

	/** 轻/普通受击相机震动（仅当攻击者或受击者为本机控制角色时在本机触发，可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HitReact|Camera")
	TSubclassOf<UCameraShakeBase> LightHitCameraShake;

	/** 重受击/击飞级相机震动（为空时回退 LightHitCameraShake，可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HitReact|Camera")
	TSubclassOf<UCameraShakeBase> HeavyHitCameraShake;

	/** 受击相机震动强度倍率 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HitReact|Camera", meta = (ClampMin = "0.0"))
	float HitCameraShakeScale = 1.0f;

	/**
	 * 解析受击蒙太奇虚函数，支持子类/蓝图覆盖扩展
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "HitReact")
	UAnimMontage* GetHitMontage(AActor* TargetActor, EHitReactionLevel ReactionLevel) const;
	virtual UAnimMontage* GetHitMontage_Implementation(AActor* TargetActor, EHitReactionLevel ReactionLevel) const;

	/**
	 * 滞空受击表现钩子 (基类默认不播放, 返回 false 回退地面受击蒙太奇):
	 * 玩家子类 UCGC_PlayerHitReact 覆盖实现, 按受击方向跳空中蒙太奇 Section
	 * @param DirectionSectionName 地面受击同约定的方向 Section 名 (无 Instigator 时为 NAME_None)
	 * @return true 表示已播放 (调用方跳过地面受击蒙太奇); false 表示未处理
	 */
	virtual bool PlayAirHitReact(ACharacter* TargetCharacter, FName DirectionSectionName) const;

	/**
	 * 播放受击蒙太奇并在非叠加模式下挂接 HitReacting 第 0 帧同步桥接
	 * （消除 PlayAnimMontage 到首次 Mesh Tick / HitStop 解冻期间的无锁空窗）
	 */
	float PlayHitMontageWithBridge(ACharacter* TargetCharacter, UAnimMontage* MontageToPlay,
	                               FName DirectionSectionName, bool bOverlayMode) const;
};
