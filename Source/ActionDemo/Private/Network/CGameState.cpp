// make by linshao

#include "Network/CGameState.h"

#include "AbilitySystemComponent.h"
#include "Character/CBaseEnemyCharacter.h"
#include "Engine/LevelStreaming.h"
#include "Engine/LevelStreamingDynamic.h"
#include "EngineUtils.h"
#include "GameplayTags/Tags.h"
#include "Net/UnrealNetwork.h"
#include "Network/ACCoopRegion.h"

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

void ACGameState::SetReplicatedRegionIndex(int32 NewIndex)
{
	if (!HasAuthority() || ReplicatedRegionIndex == NewIndex)
	{
		return;
	}
	ReplicatedRegionIndex = NewIndex;
	// OnRep 只在客户端触发，服务器本端立即应用流送
	ApplyRegionStreaming(ReplicatedRegionIndex);
}

void ACGameState::OnRep_ReplicatedRegionIndex()
{
	ApplyRegionStreaming(ReplicatedRegionIndex);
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

void ACGameState::ApplyRegionStreaming(int32 RegionIndex)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// 解析目标区域的子关卡资产：ACCoopRegion 是关卡 Actor 各端都有，按序号取第一个匹配（与 GM 缓存的排序语义一致）
	TSoftObjectPtr<UWorld> RegionLevel;
	for (TActorIterator<ACCoopRegion> It(World); It; ++It)
	{
		if (It->GetRegionIndex() == RegionIndex)
		{
			RegionLevel = It->GetRegionLevel();
			break;
		}
	}

	// 卸载其余区域的流送实例（含失效条目清理）；目标区域随后单独处理
	for (auto It = LoadedRegionLevels.CreateIterator(); It; ++It)
	{
		if (It->Key == RegionIndex && It->Value.IsValid())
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

	// 目标区域未配置子关卡 → 无内容可载（视为就绪）
	if (RegionLevel.IsNull())
	{
		return;
	}

	// 幂等：本端已在加载/已加载（含加载失败被清掉后重试的路径），跳过重复加载
	if (TWeakObjectPtr<ULevelStreamingDynamic>* Existing = LoadedRegionLevels.Find(RegionIndex);
		Existing && Existing->IsValid())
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
	return Entry->Get()->IsLevelLoaded();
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
