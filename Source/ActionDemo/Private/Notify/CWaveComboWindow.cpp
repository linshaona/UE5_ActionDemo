// make by linshao

#include "Notify/CWaveComboWindow.h"
#include "Character/CPlayerCharacter.h"
#include "Components/CCombatComponent.h"

void UCWaveComboWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration,
                                   const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	if (!MeshComp) return;
	ACPlayerCharacter* Character = Cast<ACPlayerCharacter>(MeshComp->GetOwner());
	if (!Character) return;

	UCCombatComponent* CombatComp = Character->GetCombatComponent();
	if (CombatComp)
	{
		CombatComp->OnWaveComboWindowBegin();
	}
}

void UCWaveComboWindow::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
                                 const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);

	if (!MeshComp) return;
	ACPlayerCharacter* Character = Cast<ACPlayerCharacter>(MeshComp->GetOwner());
	if (!Character) return;

	UCCombatComponent* CombatComp = Character->GetCombatComponent();
	if (CombatComp)
	{
		CombatComp->OnWaveComboWindowEnd();
	}
}

FString UCWaveComboWindow::GetNotifyName_Implementation() const
{
	return TEXT("Wave Combo Window");
}
