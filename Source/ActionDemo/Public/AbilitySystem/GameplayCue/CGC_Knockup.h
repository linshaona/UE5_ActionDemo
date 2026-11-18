// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "CGC_Knockup.generated.h"

class UAnimMontage;
class ACBaseCharacter;
class UNiagaraSystem;
class USoundBase;

/**
 * 击飞表现 GameplayCue Notify（全端本地播放击飞蒙太奇；击飞位移由伤害库服务端施加）
 *
 * 每角色类型一张本类资产（GC_Combat_Knockup_Player / GC_Combat_Knockup_Enemy / 未来的 Boss），
 * 各自配置该类型的两张蒙太奇；伤害库按 ACBaseCharacter::KnockupCueTag 派发对应 cue。
 *
 * 流程：OnExecute 置位击飞状态并把两张蒙太奇回写到角色运行时缓存 → 播放击飞蒙太奇 Start 段 →
 *       Start→Loop 与 Loop→Loop 的自循环衔接配置在蒙太奇资产内，滞空任意时长停留在 Loop →
 *       落地信号（服务器/拥有者 Landed、模拟端 OnRep，见 ACBaseCharacter::FinishKnockupMontage）
 *       按运行时缓存跳 End 段 → End 段末尾 UCNotify_PlayGetup 按缓存播起身蒙太奇
 *
 * 继承点：GetKnockupMontage 默认读本资产的 KnockupMontage 配置，BP 子类可覆盖实现特殊表现
 */
UCLASS()
class ACTIONDEMO_API UCGC_Knockup : public UGameplayCueNotify_Static
{
	GENERATED_BODY()

public:
	virtual bool OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;

protected:
	/** 本类型角色的击飞蒙太奇（Start/Loop/End 三段衔接在蒙太奇资产内配置） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Knockup")
	TObjectPtr<UAnimMontage> KnockupMontage;

	/** 本类型角色的起身蒙太奇（End 段末尾由 UCNotify_PlayGetup 按运行时缓存播放，建议 BlendIn=0） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Knockup")
	TObjectPtr<UAnimMontage> KnockupGetupMontage;

	/** 击飞起飞瞬间生成的爆发特效（可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Knockup|VFX")
	TObjectPtr<UNiagaraSystem> KnockupVFX;

	/** 击飞特效相对角色位置偏移 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Knockup|VFX")
	FVector KnockupVFXOffset = FVector::ZeroVector;

	/** 击飞起飞音效（可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Knockup|SFX")
	TObjectPtr<USoundBase> KnockupSound;

	/** 解析击飞蒙太奇（默认读本资产的 KnockupMontage 配置，BP 子类可覆盖自定义） */
	UFUNCTION(BlueprintNativeEvent, Category = "Knockup")
	UAnimMontage* GetKnockupMontage(AActor* TargetActor) const;
	virtual UAnimMontage* GetKnockupMontage_Implementation(AActor* TargetActor) const;
};
