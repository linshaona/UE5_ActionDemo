// make by linshao

#include "AbilitySystem/GameplayCue/CGC_PartnerEnrage.h"

#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
	USkeletalMeshComponent* GetTargetMesh(AActor* Target)
	{
		const ACharacter* TargetChar = Cast<ACharacter>(Target);
		return TargetChar ? TargetChar->GetMesh() : nullptr;
	}
}

bool UCGC_PartnerEnrage::OnActive_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	bool bHandled = false;
	if (EnrageOverlay)
	{
		if (USkeletalMeshComponent* TargetMesh = GetTargetMesh(MyTarget))
		{
			TargetMesh->SetOverlayMaterial(EnrageOverlay);
			bHandled = true;
		}
	}

	// 狂暴触发音仅在首次进入（OnActive）时全端本地播放，WhileActive 补挂不重播
	if (EnrageSound && MyTarget && MyTarget->GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySoundAtLocation(MyTarget, EnrageSound, MyTarget->GetActorLocation());
		bHandled = true;
	}

	return bHandled;
}

bool UCGC_PartnerEnrage::WhileActive_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	// 中途加入/相关性恢复只补挂轮廓，不重放一次性触发吼叫
	if (!EnrageOverlay)
	{
		return false;
	}

	if (USkeletalMeshComponent* TargetMesh = GetTargetMesh(MyTarget))
	{
		TargetMesh->SetOverlayMaterial(EnrageOverlay);
		return true;
	}
	return false;
}

bool UCGC_PartnerEnrage::OnRemove_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	if (USkeletalMeshComponent* TargetMesh = GetTargetMesh(MyTarget))
	{
		// 归属守卫：当前轮廓是狂暴材质才清，避免误清倒地兜底轮廓等其他系统的 overlay
		if (TargetMesh->GetOverlayMaterial() == EnrageOverlay)
		{
			TargetMesh->SetOverlayMaterial(nullptr);
		}
		return true;
	}
	return false;
}
