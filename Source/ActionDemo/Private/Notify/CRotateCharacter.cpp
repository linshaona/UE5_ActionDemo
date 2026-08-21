// make by linshao


#include "Notify/CRotateCharacter.h"

#include "Character/CPlayerCharacter.h"
#include "GameFramework/Character.h"
#include "Kismet/KismetMathLibrary.h"
#include "Utils/CGameFunctionLibrary.h"

void UCRotateCharacter::NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime,
                                   const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyTick(MeshComp, Animation, FrameDeltaTime, EventReference);
	
	AActor* Character = MeshComp->GetOwner();
	
	if (!Character)
		return;

	const FRotator CharacterRotation = Character->GetActorRotation();
	
	const FRotator InterpRotator = FMath::RInterpConstantTo(CharacterRotation,UCGameFunctionLibrary::GetTargetRotate(Character) , FrameDeltaTime, InterpSpeed);

	const FRotator TargetRotation{CharacterRotation.Pitch, InterpRotator.Yaw, CharacterRotation.Roll};
	
	Character->SetActorRotation(TargetRotation);
}

