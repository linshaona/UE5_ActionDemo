// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "CGC_PartnerEnrage.generated.h"

class UMaterialInterface;
class USoundBase;

/**
 * 减员狂暴表现 GameplayCue Notify（全端本地：红色轮廓罩身，GE 移除时清除）
 *
 * PartnerEnrageGE 为 Infinite 无 Modifier 的表现联动 GE，由 ACCoopMatchGameMode::ApplyPartnerEnrage
 * 在编队减员时对存活搭档施加。GE 持续型 tag 不走 Execute，而是 OnActive（施加时）/ WhileActive
 * （中途加入补挂）/ OnRemove（移除时），因此本类覆盖这三个事件而非 OnExecute。
 *
 * 表现复用倒地轮廓的 overlay 机制（SetOverlayMaterial）：通过 MI_EnrageOutline（父材质
 * M_KnockdownOutline，OutlineColor 覆盖为红色）与倒地轮廓同源不同色。
 *
 * OnRemove 带归属守卫：仅当前 overlay 是本狂暴材质时才清除，避免误清倒地兜底轮廓等其他系统的 overlay。
 * 已知边界：狂暴期间倒地（Area1 Boss 无倒地蒙太奇走轮廓兜底）起身时 ClearKnockdownOverlay 无条件清空
 * overlay，狂暴轮廓会随之丢失——GE 不移除也不重挂，按"倒地表现优先"取舍。
 */
UCLASS()
class ACTIONDEMO_API UCGC_PartnerEnrage : public UGameplayCueNotify_Static
{
	GENERATED_BODY()

public:
	virtual bool OnActive_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;
	virtual bool WhileActive_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;
	virtual bool OnRemove_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;

protected:
	/** 狂暴轮廓材质（配 MIC：父材质 M_KnockdownOutline，OutlineColor 覆盖为红色） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "PartnerEnrage")
	TObjectPtr<UMaterialInterface> EnrageOverlay;

	/** 狂暴触发瞬间播放的吼叫/能量音效（仅 OnActive 全端本地播，可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "PartnerEnrage|SFX")
	TObjectPtr<USoundBase> EnrageSound;
};
