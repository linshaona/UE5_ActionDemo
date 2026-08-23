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

	if (!MeshComp) return;
	AActor* Character = MeshComp->GetOwner();
	if (!Character) return;

	const FRotator CurrentRot = Character->GetActorRotation();
	const FRotator TargetRot = UCGameFunctionLibrary::GetTargetRotate(Character);

	// 使用 RInterpTo 平滑插值旋转 Yaw
	const FRotator InterpRot = FMath::RInterpTo(CurrentRot, TargetRot, FrameDeltaTime, InterpSpeed > 0.0f ? InterpSpeed : 15.0f);
	const FRotator FinalRot(CurrentRot.Pitch, InterpRot.Yaw, CurrentRot.Roll);

	Character->SetActorRotation(FinalRot);
}

