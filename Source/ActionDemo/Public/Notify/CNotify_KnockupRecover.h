// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "CNotify_KnockupRecover.generated.h"

class USkeletalMeshComponent;
class UAnimSequenceBase;
struct FAnimNotifyEventReference;

/**
 * 击飞解锁通知：放在起身蒙太奇末尾，服务端移除无限时长的击飞技能锁 GE
 * （Abilities.State.Knockdown，由 UCCombatDamageLibrary 击飞时套上）。
 * 无锁时空操作——起身蒙太奇可能被扫倒(KnockDown)等其他场景复用。
 * 客户端不做状态变更：锁 GE 移除后 tag 随复制对齐各端
 */
UCLASS(meta = (DisplayName = "Knockup Recover (解除击飞锁)"))
class ACTIONDEMO_API UCNotify_KnockupRecover : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};
