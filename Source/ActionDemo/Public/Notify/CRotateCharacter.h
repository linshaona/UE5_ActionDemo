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
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float InterpSpeed = 500.0f;

};
