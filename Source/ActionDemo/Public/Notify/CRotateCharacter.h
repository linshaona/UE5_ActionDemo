// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "CBaseAnimNotifyState.h"
#include "CRotateCharacter.generated.h"

/**
 * 
 */
UCLASS()
class ACTIONDEMO_API UCRotateCharacter : public UCBaseAnimNotifyState
{
	GENERATED_BODY()
public:
	virtual void NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference) override;


protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rotate", meta = (ToolTip = "旋转角速度 (度/秒)，例如 500.0f 代表每秒最多旋转 500 度"))
	float InterpSpeed = 360.0f;

};
