// make by linshao

#include "AbilitySystem/GameplayCue/CGC_PartnerEnrage.h"

#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"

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

bool UCGC_PartnerEnrage::WhileActive_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	// 中途加入/补挂同 OnActive：SetOverlayMaterial 幂等
	return OnActive_Implementation(MyTarget, Parameters);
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
