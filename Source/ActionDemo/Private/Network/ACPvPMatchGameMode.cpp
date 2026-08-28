// make by linshao

#include "Network/ACPvPMatchGameMode.h"

#include "GameplayTags/Tags.h"
#include "AbilitySystemComponent.h"
#include "Player/CPlayerState.h"

ACPvPMatchGameMode::ACPvPMatchGameMode()
{
	// 两人到齐即自动开局，无需房主手动触发
	bAutoBeginWhenFull = true;
}

FName ACPvPMatchGameMode::GetSpawnPointTagForTeam(int32 TeamId) const
{
	return TeamId == 0 ? FName(TEXT("PvP_A")) : FName(TEXT("PvP_B"));
}

void ACPvPMatchGameMode::HandlePlayerDeath(ACPlayerState* DeadPlayer)
{
	// PvP 无重生：存活的一方获胜；双方同时倒下判平局（Winner 为空）
	APlayerState* Winner = nullptr;
	for (APlayerState* PS : GameState->PlayerArray)
	{
		const ACPlayerState* CPS = Cast<ACPlayerState>(PS);
		const UAbilitySystemComponent* ASC = CPS ? CPS->GetAbilitySystemComponent() : nullptr;
		if (CPS && CPS != DeadPlayer && ASC && !ASC->HasMatchingGameplayTag(CTags::Status::Dead))
		{
			Winner = PS;
			break;
		}
	}

	FinishMatch(EMatchPhase::PvpFinished, Winner);
}
