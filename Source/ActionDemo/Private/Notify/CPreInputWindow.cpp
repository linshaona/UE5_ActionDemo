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
		// 注意：不要在此处清空 PreInputTag，以保留玩家在窗口开启前（如攻击前摇/非窗口期）按下的预输入缓冲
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
