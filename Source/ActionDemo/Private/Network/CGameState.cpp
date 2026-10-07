// make by linshao

#include "Network/CGameState.h"

#include "AbilitySystemComponent.h"
#include "Character/CBaseEnemyCharacter.h"
#include "GameplayTags/Tags.h"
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
	DOREPLIFETIME(ACGameState, BossEnemies);
	DOREPLIFETIME(ACGameState, CountdownSeconds);
	DOREPLIFETIME(ACGameState, RegionResetCountdown);
	DOREPLIFETIME(ACGameState, RegionResetCountdownTotal);
	DOREPLIFETIME(ACGameState, RematchConfirmedPlayers);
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
	// 阶段离开结果态（如协作区域重置回落）时防御性清空重开确认，避免残留到下一轮
	if (MatchPhase != EMatchPhase::PvpFinished && MatchPhase != EMatchPhase::CoopVictory)
	{
		ClearRematchConfirmations();
	}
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

void ACGameState::SetBossEnemies(const TArray<ACBaseEnemyCharacter*>& InBosses)
{
	if (!HasAuthority())
	{
		return;
	}
	BossEnemies.Reset();
	for (ACBaseEnemyCharacter* Boss : InBosses)
	{
		BossEnemies.Add(Boss);
	}
}

ACBaseEnemyCharacter* ACGameState::GetBossEnemy() const
{
	// 兼容旧单 Boss 语义：第一只未挂 Status.Dead 的编队成员（HUD 单条/调试命令仍按存活目标取）
	for (const TObjectPtr<ACBaseEnemyCharacter>& Boss : BossEnemies)
	{
		const UAbilitySystemComponent* ASC = Boss ? Boss->GetAbilitySystemComponent() : nullptr;
		if (ASC && !ASC->HasMatchingGameplayTag(CTags::Status::Dead))
		{
			return Boss;
		}
	}
	return BossEnemies.Num() > 0 ? BossEnemies[0].Get() : nullptr;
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

bool ACGameState::IsRematchConfirmed(APlayerState* InPlayer) const
{
	return InPlayer != nullptr && RematchConfirmedPlayers.Contains(InPlayer);
}

void ACGameState::AddRematchConfirmation(APlayerState* InPlayer)
{
	if (!HasAuthority() || !InPlayer)
	{
		return;
	}

	// 仅结果阶段接受确认（PvP 结算 / 协作通关）；进行中等阶段一律拒绝
	if (MatchPhase != EMatchPhase::PvpFinished && MatchPhase != EMatchPhase::CoopVictory)
	{
		return;
	}

	// 幂等：重复确认直接忽略（客户端按钮点击去重之外的服务器侧兜底）
	if (RematchConfirmedPlayers.Contains(InPlayer) || !PlayerArray.Contains(InPlayer))
	{
		return;
	}

	RematchConfirmedPlayers.Add(InPlayer);
	// 服务器本端即时广播（客户端走 OnRep）
	OnRematchConfirmationChanged.Broadcast();

	// 全员到齐：交给 GameMode 发起重开旅行
	if (PlayerArray.Num() > 0 && RematchConfirmedPlayers.Num() >= PlayerArray.Num())
	{
		OnAllRematchConfirmed.Broadcast();
	}
}

void ACGameState::ClearRematchConfirmations()
{
	if (!HasAuthority() || RematchConfirmedPlayers.IsEmpty())
	{
		return;
	}
	RematchConfirmedPlayers.Empty();
	OnRematchConfirmationChanged.Broadcast();
}

void ACGameState::OnRep_RematchConfirmedPlayers()
{
	OnRematchConfirmationChanged.Broadcast();
}
