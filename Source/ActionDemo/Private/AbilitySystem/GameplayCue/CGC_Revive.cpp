// make by linshao

#include "AbilitySystem/GameplayCue/CGC_Revive.h"

#include "Character/CPlayerCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"

bool UCGC_Revive::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	// OnExecute 会在服务器与所有客户端本地各执行一次，无需按 Role 区分；
	// 表现统一收口到角色的 PresentRevive（退出布娃娃 + 起身蒙太奇，幂等，OnRep_Alive 兜底重复调用无害）
	ACPlayerCharacter* TargetCharacter = Cast<ACPlayerCharacter>(MyTarget);
	if (!TargetCharacter)
	{
		return false;
	}

	TargetCharacter->PresentRevive();

	const FVector SpawnLoc = TargetCharacter->GetActorLocation() + ReviveVFXOffset;
	if (ReviveVFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			TargetCharacter->GetWorld(), ReviveVFX, SpawnLoc, TargetCharacter->GetActorRotation());
	}
	if (ReviveSound)
	{
		UGameplayStatics::PlaySoundAtLocation(TargetCharacter, ReviveSound, SpawnLoc);
	}

	return true;
}
