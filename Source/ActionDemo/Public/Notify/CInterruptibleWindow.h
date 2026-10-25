// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Notify/CBaseAnimNotifyState.h"
#include "GameplayTagContainer.h"
#include "GameplayTags/Tags.h"
#include "CInterruptibleWindow.generated.h"

/**
 * 攻击可打断窗口通知状态（默认伪霸体规则下的唯一可打断段）
 *
 * 在 NotifyBegin 到 NotifyEnd 期间为角色赋予可打断标签 (Window.Interruptible)：
 * 硬直保护角色（CBaseEnemyCharacter::bAttackHitArmor，Boss 默认开）攻击期间
 * 默认不受击打断（伤害库跳过 CancelAbilities，表现走叠加 flinch），
 * 仅当攻击蒙太奇处于本窗口内才可被打断（取消攻击 GA + 全身受击蒙太奇 = 历史行为）。
 *
 * 摆放位置：Boss 攻击蒙太奇的前摇段（"起手 → 出招判定前"）；某招要全程可打断就整段摆满，
 * 不摆 = 该招全程伪霸体。真击飞（未免疫目标进入击飞位移）与致死一击不受本规则限制，照常打断。
 *
 * tag 由蒙太奇播放端的 AnimInstance 本地加/删（各端各自触发，不走复制）——
 * 打断判定只在服务器（它自己播着攻击蒙太奇，窗口状态本地准确）；
 * 受击表现无模式区分（受击蒙太奇 UpperBody 槽位叠加，见 UCGC_BaseHitReact），
 * 打断与否唯一体现为攻击 GA 是否被伤害库取消。
 */
UCLASS(meta = (DisplayName = "Interruptible Window"))
class ACTIONDEMO_API UCInterruptibleWindow : public UCBaseAnimNotifyState
{
	GENERATED_BODY()

public:
	UCInterruptibleWindow();

protected:
	/** 可打断窗口期间赋予的标签，默认包含 Window.Interruptible */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interruptible")
	FGameplayTagContainer Tags;

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};
