// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "CNotify_PlayGetup.generated.h"

class USkeletalMeshComponent;
class UAnimSequenceBase;
struct FAnimNotifyEventReference;

/**
 * 击飞起身通知：放在击飞蒙太奇 End 段末尾，播放头经过时为角色播放起身蒙太奇。
 * 起身蒙太奇读自 ACBaseCharacter::GetKnockupGetupMontage（角色子类各自配置）。
 * 注意：起身蒙太奇建议 BlendIn=0，避免从躺姿混合进站立的闪帧（同复活起身蒙太奇的坑）
 */
UCLASS(meta = (DisplayName = "Knockup Play Getup"))
class ACTIONDEMO_API UCNotify_PlayGetup : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};
