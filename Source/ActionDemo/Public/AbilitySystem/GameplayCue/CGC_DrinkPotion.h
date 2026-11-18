// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "CGC_DrinkPotion.generated.h"

class UAnimMontage;
class UNiagaraSystem;
class USoundBase;

/**
 * 喝药蒙太奇表现 GameplayCue Notify (静态/瞬间型)
 * 响应标签: GameplayCue.Combat.DrinkPotion
 *
 * 背景：喝药 GA 为 ServerOnly，其 PlayMontageAndWait 只在服务器本地执行——客户端看不到喝药动画。
 * 表现广播走 cue：GA 服务器激活时 ExecuteGameplayCue 广播本标签，蒙太奇经 SourceObject 携带，
 * 角色 avatar 同时塞进 Instigator/EffectCauser 双字段（HitReact 同款兜底数据）。
 * 各端 cue 内本地播蒙太奇（Authority 跳过防双播——服务器由 GA 自身任务播放，保完成/打断回调）。
 * MyTarget 三级解析：MyTarget → EffectCauser → Instigator（防 cue 管理器把 avatar 解析成
 * PlayerState——ASC 挂 PlayerState 的架构约定下此风险真实存在）。
 *
 * ⚠️ 资产侧铁律（2026-11-16 排查一整轮的教训）：GC_Combat_DrinkPotion 资产必须存在且
 * gameplayCueTag 精确等于本 tag——ExecuteGameplayCue 对未注册 tag 静默空路由（无警告无日志），
 * 表现全端失效。删改资产时先想到这里。
 */
UCLASS()
class ACTIONDEMO_API UCGC_DrinkPotion : public UGameplayCueNotify_Static
{
	GENERATED_BODY()

public:
	UCGC_DrinkPotion();

	virtual bool OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;

protected:
	/** HP 药生效瞬间在角色身上播放的回复特效（RawMagnitude == 1 时全端触发，可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Potion|VFX")
	TObjectPtr<UNiagaraSystem> HpHealVFX;

	/** BP 蓝药生效瞬间在角色身上播放的回复特效（RawMagnitude == 2 时全端触发，可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Potion|VFX")
	TObjectPtr<UNiagaraSystem> ManaHealVFX;

	/** 回复特效挂载插槽名（为空则挂载到 Mesh 根点跟随角色） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Potion|VFX")
	FName HealVFXSocketName = NAME_None;

	/** 回复特效相对偏移 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Potion|VFX")
	FVector HealVFXOffset = FVector::ZeroVector;

	/** 药水生效瞬间音效（可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Potion|SFX")
	TObjectPtr<USoundBase> HealSound;
};
