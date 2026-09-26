// make by linshao

#include "Notify/CNotify_PlayGetup.h"

#include "Character/CBaseCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"

void UCNotify_PlayGetup::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
	ACBaseCharacter* BaseChar = Cast<ACBaseCharacter>(Owner);
	ACharacter* Character = Cast<ACharacter>(Owner);
	if (!BaseChar || !Character)
	{
		return;
	}

	// 各端本地播放起身蒙太奇（引用由 UCGC_Knockup 播放时回写进角色运行时缓存，全端信号天然同步）
	if (UAnimMontage* GetupMontage = BaseChar->GetActiveKnockupGetupMontage())
	{
		// UE_LOG(LogTemp, Display, TEXT("[Knockup] %s 起身 Notify 触发,播放起身蒙太奇[%s]"), *Owner->GetName(), *GetupMontage->GetName());
		Character->PlayAnimMontage(GetupMontage);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[Knockup] %s 起身 Notify 触发,但起身蒙太奇缓存为空,无法播放"), *Owner->GetName());
	}
}
