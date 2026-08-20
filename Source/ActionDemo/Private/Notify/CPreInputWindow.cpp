// make by linshao

#include "Notify/CPreInputWindow.h"
#include "Character/CPlayerCharacter.h"
#include "Components/CCombatComponent.h"

void UCPreInputWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration,
                                   const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	if (!MeshComp) return;
	ACPlayerCharacter* Character = Cast<ACPlayerCharacter>(MeshComp->GetOwner());
	if (!Character) return;

	UCCombatComponent* CombatComp = Character->GetCombatComponent();
	if (CombatComp)
	{
		CombatComp->SetCanPreInput(true);
		CombatComp->SetPreInputTag(FGameplayTag::EmptyTag);
	}
}

void UCPreInputWindow::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
                                 const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);

	if (!MeshComp) return;
	ACPlayerCharacter* Character = Cast<ACPlayerCharacter>(MeshComp->GetOwner());
	if (!Character) return;

	UCCombatComponent* CombatComp = Character->GetCombatComponent();
	if (CombatComp)
	{
		CombatComp->TryConsumePreInput();
		CombatComp->SetCanPreInput(false);
	}
}
