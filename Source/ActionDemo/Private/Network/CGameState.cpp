// make by linshao

#include "Network/CGameState.h"

#include "Net/UnrealNetwork.h"

ACGameState::ACGameState()
{
	// 阶段/倒计时变化需要及时同步给客户端 HUD
	SetNetUpdateFrequency(10.0f);
}

void ACGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ACGameState, MatchMode);
	DOREPLIFETIME(ACGameState, MatchPhase);
	DOREPLIFETIME(ACGameState, WinnerPlayerState);
	DOREPLIFETIME(ACGameState, BossEnemy);
	DOREPLIFETIME(ACGameState, CountdownSeconds);
	DOREPLIFETIME(ACGameState, RegionResetCountdown);
	DOREPLIFETIME(ACGameState, RegionResetCountdownTotal);
}

void ACGameState::SetMatchMode(EMatchMode InMode)
{
	if (!HasAuthority())
	{
		return;
	}
	MatchMode = InMode;
}

void ACGameState::SetMatchPhase(EMatchPhase InPhase)
{
	if (!HasAuthority() || MatchPhase == InPhase)
	{
		return;
	}
	MatchPhase = InPhase;
	// 监听服务器上房主 HUD 即时响应（客户端走 OnRep）
	OnMatchPhaseChanged.Broadcast(MatchPhase);
}

void ACGameState::OnRep_MatchPhase()
{
	OnMatchPhaseChanged.Broadcast(MatchPhase);
}

void ACGameState::SetWinnerPlayerState(APlayerState* InWinner)
{
	if (!HasAuthority())
	{
		return;
	}
	WinnerPlayerState = InWinner;
}

void ACGameState::SetBossEnemy(ACBaseEnemyCharacter* InBoss)
{
	if (!HasAuthority())
	{
		return;
	}
	BossEnemy = InBoss;
}

void ACGameState::SetCountdownSeconds(int32 InSeconds)
{
	if (!HasAuthority())
	{
		return;
	}
	CountdownSeconds = InSeconds;
}

void ACGameState::SetRegionResetCountdown(float TimeRemaining, float TotalDuration)
{
	if (!HasAuthority())
	{
		return;
	}
	RegionResetCountdownTotal = TotalDuration;
	if (FMath::IsNearlyEqual(RegionResetCountdown, TimeRemaining))
	{
		return; // 值未变化不广播，避免复制/委托噪音
	}
	RegionResetCountdown = TimeRemaining;
	// 监听服务器上房主 HUD 即时响应（客户端走 OnRep）
	OnRegionResetCountdownChanged.Broadcast(RegionResetCountdown, RegionResetCountdownTotal);
}

void ACGameState::OnRep_RegionResetCountdown()
{
	OnRegionResetCountdownChanged.Broadcast(RegionResetCountdown, RegionResetCountdownTotal);
}
