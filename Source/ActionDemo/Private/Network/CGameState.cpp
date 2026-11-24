// make by linshao

#include "Network/CGameState.h"

#include "AbilitySystemComponent.h"
#include "Algo/AnyOf.h"
#include "Character/CBaseEnemyCharacter.h"
#include "Engine/Level.h"
#include "Engine/LevelStreaming.h"
#include "Engine/LevelStreamingDynamic.h"
#include "EngineUtils.h"
#include "GameplayTags/Tags.h"
#include "Net/UnrealNetwork.h"
#include "Network/ACCoopRegion.h"

namespace
{
	void UpdateRegionEntranceGates(const ACGameState& GameState)
	{
		UWorld* World = GameState.GetWorld();
		if (!World)
		{
			return;
		}

		static const FName EntranceGateTag(TEXT("RegionEntranceGate"));
		const int32 RegionIndex = GameState.GetReplicatedRegionIndex();
		const FName RegionTag = RegionIndex >= 0
			? FName(*FString::Printf(TEXT("Region_%d"), RegionIndex))
			: NAME_None;
		const EMatchPhase Phase = GameState.GetMatchPhase();
		const bool bSealActiveRegion = RegionIndex >= 0 &&
			(Phase == EMatchPhase::BossIntro || Phase == EMatchPhase::Countdown ||
			 Phase == EMatchPhase::InProgress || Phase == EMatchPhase::CoopDefeat);

		// The persistent level supplies the same actors on each peer. Apply both
		// visibility and collision locally from the replicated match state.
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(EntranceGateTag))
			{
				const bool bClosed = bSealActiveRegion && It->ActorHasTag(RegionTag);
				It->SetActorHiddenInGame(!bClosed);
				It->SetActorEnableCollision(bClosed);
			}
		}
	}
}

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
	DOREPLIFETIME(ACGameState, ReplicatedRegionIndex);
	DOREPLIFETIME(ACGameState, PreloadedRegionIndex);
	DOREPLIFETIME(ACGameState, ClearedRegionIndices);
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
	OnRep_MatchPhase();
}

void ACGameState::OnRep_MatchPhase()
{
	UpdateRegionEntranceGates(*this);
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

bool ACGameState::HasRegionEncounter() const
{
	if (MatchMode == EMatchMode::PvP)
	{
		return false;
	}
	if (PreloadedRegionIndex >= 0 || ReplicatedRegionIndex >= 0)
	{
		return true;
	}

	// 客户端收到区域索引之前，也可从主关卡的区域标记识别区域对局。
	const UWorld* World = GetWorld();
	return World && TActorIterator<ACCoopRegion>(World);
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

void ACGameState::SetReplicatedRegionIndex(int32 NewIndex)
{
	if (!HasAuthority() || ReplicatedRegionIndex == NewIndex)
	{
		return;
	}
	ReplicatedRegionIndex = NewIndex;
	// OnRep 只在客户端触发，服务器本端立即应用流送
	OnRep_RegionStreamingIndices();
}

void ACGameState::SetPreloadedRegionIndex(int32 NewIndex)
{
	if (!HasAuthority() || PreloadedRegionIndex == NewIndex)
	{
		return;
	}
	PreloadedRegionIndex = NewIndex;
	OnRep_RegionStreamingIndices();
}

void ACGameState::OnRep_RegionStreamingIndices()
{
	UpdateRegionEntranceGates(*this);
	ApplyRegionStreaming();
}

void ACGameState::MarkRegionCleared(int32 RegionIndex)
{
	if (!HasAuthority() || ClearedRegionIndices.Contains(RegionIndex))
	{
		return;
	}

	ClearedRegionIndices.Add(RegionIndex);
	OnRep_ClearedRegionIndices();
	ForceNetUpdate();
}

void ACGameState::OnRep_ClearedRegionIndices()
{
	UWorld* World = GetWorld();
	if (!World || ClearedRegionIndices.IsEmpty())
	{
		return;
	}

	TSet<FName> OpenExitTags;
	for (const int32 RegionIndex : ClearedRegionIndices)
	{
		OpenExitTags.Add(FName(*FString::Printf(TEXT("Region_%d"), RegionIndex)));
	}

	static const FName ExitGateTag(TEXT("RegionExitGate"));
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(ExitGateTag) && Algo::AnyOf(It->Tags, [&OpenExitTags](const FName Tag)
		{
			return OpenExitTags.Contains(Tag);
		}))
		{
			It->SetActorHiddenInGame(true);
			It->SetActorEnableCollision(false);
		}
	}
}

void ACGameState::ReloadRegion(const int32 RegionIndex)
{
	if (!HasAuthority())
	{
		return;
	}

	++RegionReloadSerial;
	ReloadRegionLocal(RegionIndex, RegionReloadSerial);
	MulticastReloadRegion(RegionIndex, RegionReloadSerial);
}

void ACGameState::ApplyRegionStreaming()
{
	for (auto It = LoadedRegionLevels.CreateIterator(); It; ++It)
	{
		if ((It->Key == ReplicatedRegionIndex || It->Key == PreloadedRegionIndex) && It->Value.IsValid())
		{
			continue;
		}
		if (ULevelStreaming* Stale = It->Value.Get())
		{
			UE_LOG(LogTemp, Display, TEXT("[RegionStream] 卸载区域 %d 子关卡实例"), It->Key);
			Stale->SetIsRequestingUnloadAndRemoval(true);
		}
		It.RemoveCurrent();
	}

	LoadRegionIfNeeded(ReplicatedRegionIndex);
	if (PreloadedRegionIndex != ReplicatedRegionIndex)
	{
		LoadRegionIfNeeded(PreloadedRegionIndex);
	}
}

void ACGameState::LoadRegionIfNeeded(int32 RegionIndex)
{
	UWorld* World = GetWorld();
	if (!World || RegionIndex < 0)
	{
		return;
	}

	if (const TWeakObjectPtr<ULevelStreamingDynamic>* Existing = LoadedRegionLevels.Find(RegionIndex);
		Existing && Existing->IsValid())
	{
		return;
	}

	TSoftObjectPtr<UWorld> RegionLevel;
	for (TActorIterator<ACCoopRegion> It(World); It; ++It)
	{
		if (It->GetRegionIndex() == RegionIndex)
		{
			RegionLevel = It->GetRegionLevel();
			break;
		}
	}
	if (RegionLevel.IsNull())
	{
		return;
	}

	bool bOutSuccess = false;
	const FString InstanceName = FString::Printf(TEXT("Region_%d"), RegionIndex);
	// 子关卡按世界坐标原地搭建，恒等变换加载
	ULevelStreamingDynamic* Instance = ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(
		World, RegionLevel, FTransform::Identity, bOutSuccess, InstanceName);
	if (!bOutSuccess || !Instance)
	{
		UE_LOG(LogTemp, Error, TEXT("[RegionStream] 区域 %d 子关卡 %s 加载失败（开局门禁将按就绪放行）"),
			RegionIndex, *RegionLevel.ToString());
		return;
	}

	LoadedRegionLevels.Add(RegionIndex, Instance);
	UE_LOG(LogTemp, Display, TEXT("[RegionStream] 区域 %d 子关卡开始异步加载（%s）"), RegionIndex, *InstanceName);
}

bool ACGameState::IsRegionContentLoaded(int32 RegionIndex) const
{
	// 从未登记 = 区域未配置子关卡（或加载失败已放弃），视为就绪
	const TWeakObjectPtr<ULevelStreamingDynamic>* Entry = LoadedRegionLevels.Find(RegionIndex);
	if (!Entry || !Entry->IsValid())
	{
		return true;
	}
	return Entry->Get()->IsLevelVisible();
}

const ULevel* ACGameState::GetRegionStreamingLevel(const int32 RegionIndex) const
{
	const TWeakObjectPtr<ULevelStreamingDynamic>* Entry = LoadedRegionLevels.Find(RegionIndex);
	const ULevelStreamingDynamic* Instance = Entry ? Entry->Get() : nullptr;
	return Instance ? Instance->GetLoadedLevel() : nullptr;
}

bool ACGameState::IsRegionStreamingLevel(const ULevel* Level) const
{
	if (!Level)
	{
		return false;
	}
	return Algo::AnyOf(LoadedRegionLevels, [Level](const auto& Entry)
	{
		const ULevelStreamingDynamic* Instance = Entry.Value.Get();
		return Instance && Instance->GetLoadedLevel() == Level;
	});
}

UWorld* ACGameState::GetRegionStreamingWorld(const int32 RegionIndex) const
{
	const ULevel* LoadedLevel = GetRegionStreamingLevel(RegionIndex);
	return LoadedLevel ? LoadedLevel->GetTypedOuter<UWorld>() : nullptr;
}

void ACGameState::ReloadRegionLocal(const int32 RegionIndex, const int32 Serial)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	TSoftObjectPtr<UWorld> RegionLevel;
	for (TActorIterator<ACCoopRegion> It(World); It; ++It)
	{
		if (It->GetRegionIndex() == RegionIndex)
		{
			RegionLevel = It->GetRegionLevel();
			break;
		}
	}

	if (TWeakObjectPtr<ULevelStreamingDynamic>* Existing = LoadedRegionLevels.Find(RegionIndex);
		Existing && Existing->IsValid())
	{
		if (ULevelStreaming* Stale = Existing->Get())
		{
			UE_LOG(LogTemp, Display, TEXT("[RegionStream] 重载前卸载区域 %d 旧实例"), RegionIndex);
			Stale->SetIsRequestingUnloadAndRemoval(true);
		}
		LoadedRegionLevels.Remove(RegionIndex);
	}

	if (RegionLevel.IsNull())
	{
		return;
	}

	bool bOutSuccess = false;
	const FString InstanceName = FString::Printf(TEXT("Region_%d_Reload_%d"), RegionIndex, Serial);
	ULevelStreamingDynamic* Instance = ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(
		World, RegionLevel, FTransform::Identity, bOutSuccess, InstanceName);
	if (!bOutSuccess || !Instance)
	{
		UE_LOG(LogTemp, Error, TEXT("[RegionStream] 区域 %d 重载失败：%s"), RegionIndex, *RegionLevel.ToString());
		return;
	}

	LoadedRegionLevels.Add(RegionIndex, Instance);
	UE_LOG(LogTemp, Display, TEXT("[RegionStream] 区域 %d 子关卡重载开始（%s）"), RegionIndex, *InstanceName);
}

void ACGameState::MulticastReloadRegion_Implementation(const int32 RegionIndex, const int32 Serial)
{
	// 服务器已在 ReloadRegion 里同步执行，避免同一帧重复卸载/加载
	if (!HasAuthority())
	{
		ReloadRegionLocal(RegionIndex, Serial);
	}
}
