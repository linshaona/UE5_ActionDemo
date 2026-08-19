// make by linshao


#include "Notify/CCombatWindow.h"

#include "AbilitySystemComponent.h"
#include "Character/CPlayerCharacter.h"

class ACPlayerCharacter;

void UCCombatWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration,
                                 const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	
	if (!MeshComp)
		return;
	
	ACPlayerCharacter* Player = Cast<ACPlayerCharacter>(MeshComp->GetOwner());
	if (!Player) return;
	
	UAbilitySystemComponent *ASC = Player->GetAbilitySystemComponent();
	if (!ASC) return;
	
	ASC->AddLooseGameplayTags(Tags);
}

void UCCombatWindow::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
	
	if (!MeshComp)
		return;

	const ACPlayerCharacter* Player = Cast<ACPlayerCharacter>(MeshComp->GetOwner());
	if (!Player) return;
	
	UAbilitySystemComponent *ASC = Player->GetAbilitySystemComponent();
	if (!ASC) return;
	
	ASC->RemoveLooseGameplayTags(Tags);
}
