// make by linshao


#include "AbilitySystem/GameplayCue/CGC_PlayerHitReact.h"

#include "GameFramework/Character.h"

bool UCGC_PlayerHitReact::PlayAirHitReact(ACharacter* TargetCharacter, const FName DirectionSectionName) const
{
	if (!AirHitMontage)
	{
		return false;
	}

	// 与地面受击同约定: 按受击方向跳 Section (F_0/F_L_90/F_R_90/B_180, 斜 45° 就近折算)
	const float PlayRet = PlayHitMontageWithBridge(TargetCharacter, AirHitMontage, DirectionSectionName, /*bOverlayMode=*/false);
	return PlayRet > 0.f;
}
