// make by linshao

#include "Network/ACPvPMatchGameMode.h"

#include "GameplayTags/Tags.h"
#include "AbilitySystemComponent.h"
#include "Player/CPlayerState.h"
#include "TimerManager.h"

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
	// 旁观不再自动进入：由死亡 UI 的 [进入旁观] 按钮请求（同 Coop，见 ACPlayerController::ServerEnterSpectate）；
	// 这里只负责延迟判负（旁观请求与判负先后无依赖）
	SchedulePvpVerdict();
}

void ACPvPMatchGameMode::SchedulePvpVerdict()
{
	// 全局一个判负定时器：双方同帧倒地不重复启
	if (!HasAuthority() || PvpVerdictTimerHandle.IsValid())
	{
		return;
	}

	GetWorld()->GetTimerManager().SetTimer(
		PvpVerdictTimerHandle,
		FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			PvpVerdictTimerHandle.Invalidate();
			ExecutePvpVerdict();
		}),
		PvpVerdictDelay,
		false);
	UE_LOG(LogTemp, Display, TEXT("[PvP] %.1f 秒后判负"), PvpVerdictDelay);
}

void ACPvPMatchGameMode::ExecutePvpVerdict()
{
	if (!HasAuthority() || !GetMatchState() || GetMatchState()->GetMatchPhase() != EMatchPhase::InProgress)
	{
		return; // 已被中途结算（如有人退出触发的 Logout 判负）
	}

	// 存活的一方获胜；双方都倒下判平局（Winner 为空）
	APlayerState* Winner = nullptr;
	for (APlayerState* PS : GameState->PlayerArray)
	{
		const ACPlayerState* CPS = Cast<ACPlayerState>(PS);
		const UAbilitySystemComponent* ASC = CPS ? CPS->GetAbilitySystemComponent() : nullptr;
		if (CPS && ASC && !ASC->HasMatchingGameplayTag(CTags::Status::Dead))
		{
			Winner = PS;
			break;
		}
	}

	FinishMatch(EMatchPhase::PvpFinished, Winner);
}
