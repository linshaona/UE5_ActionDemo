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

	// 使用 RInterpConstantTo 进行固定角速度（度/秒）的平滑旋转
	const float Speed = InterpSpeed > 0.0f ? InterpSpeed : 360.0f;
	const FRotator InterpRot = FMath::RInterpConstantTo(CurrentRot, TargetRot, FrameDeltaTime, Speed);
	const FRotator FinalRot(CurrentRot.Pitch, InterpRot.Yaw, CurrentRot.Roll);

	Character->SetActorRotation(FinalRot);
}

