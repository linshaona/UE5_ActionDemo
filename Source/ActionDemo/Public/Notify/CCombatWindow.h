// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "CBaseAnimNotifyState.h"
#include "GameplayTagContainer.h"

#include "GameplayTags/Tags.h"

#include "CCombatWindow.generated.h"

/**
 * 
 */
UCLASS()
class ACTIONDEMO_API UCCombatWindow : public UCBaseAnimNotifyState
{
	GENERATED_BODY()
	
	
protected:
	UPROPERTY(EditAnywhere)
	FGameplayTagContainer Tags{CTags::Window::Combat};
	
public:
	virtual void NotifyBegin(USkeletalMeshComponent * MeshComp, UAnimSequenceBase * Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};
