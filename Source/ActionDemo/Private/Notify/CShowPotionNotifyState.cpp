// make by linshao

#include "Notify/CShowPotionNotifyState.h"

#include "Character/CPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

void UCShowPotionNotifyState::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	if (ACPlayerCharacter* PlayerChar = Cast<ACPlayerCharacter>(MeshComp ? MeshComp->GetOwner() : nullptr))
	{
		PlayerChar->SetPotionMeshVisible(true);
	}
}

void UCShowPotionNotifyState::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);

	if (ACPlayerCharacter* PlayerChar = Cast<ACPlayerCharacter>(MeshComp ? MeshComp->GetOwner() : nullptr))
	{
		PlayerChar->SetPotionMeshVisible(false);
	}
}
