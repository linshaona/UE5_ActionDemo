// make by linshao

#include "Games/CGameMode.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Character/CBaseEnemyCharacter.h"
#include "Character/CBossEnemy.h"
#include "Character/CPlayerCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTags/Tags.h"
#include "LevelSequence.h"
#include "LevelSequencePlayer.h"
#include "MovieScene.h"
#include "Network/ACCoopRegion.h"
#include "Player/CPlayerState.h"
#include "TimerManager.h"

namespace
{
	/** 开战区/区域重载完成轮询周期（秒） */
	constexpr float RegionCheckInterval = 0.5f;
}

ACGameMode::ACGameMode()
{
	// Single 也统一挂 ACGameState：模式、阶段、区域索引、Boss 登记和重置倒计时都由 GS 复制/广播
	GameStateClass = ACGameState::StaticClass();
}

void ACGameMode::InitGameState()
{
	Super::InitGameState();

	if (ACGameState* MatchGS = GetMatchState())
	{
		MatchGS->SetMatchMode(GetMatchMode());
		if (GetCurrentRegion())
		{
			MatchGS->SetPreloadedRegionIndex(CurrentRegionIndex);
		}
	}
}

void ACGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	// 初始化 GAS 全局数据（初始化 GameplayCueManager 并加载 Cue 路径）
	UAbilitySystemGlobals::Get().InitGlobalData();

	if (!UsesRegionFlow())
	{
		return;
	}

	CacheRegions();
	GetWorld()->GetTimerManager().SetTimer(
		ArenaCheckTimerHandle,
		FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			CheckArenaEnter();
		}),
		RegionCheckInterval,
		true);
}

void ACGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	RegisterDeathListener(NewPlayer);
}

void ACGameMode::Logout(AController* Exiting)
{
	if (APlayerController* PC = Cast<APlayerController>(Exiting))
	{
		if (ACPlayerState* PS = PC->GetPlayerState<ACPlayerState>())
		{
			if (UAbilitySystemComponent* ASC = PS->GetAbilitySystemComponent())
			{
				if (const FDelegateHandle* Handle = DeathDelegateHandles.Find(PC))
				{
					ASC->UnregisterGameplayTagEvent(*Handle, CTags::Status::Dead, EGameplayTagEventType::NewOrRemoved);
				}
			}
		}
		DeathDelegateHandles.Remove(PC);
	}

	Super::Logout(Exiting);
}

float ACGameMode::GetRespawnCountdown(const APlayerController* ForPC) const
{
	return SingleRespawnDelay;
}

bool ACGameMode::RequestPlayerRespawn(APlayerController* ForPC)
{
	ACPlayerCharacter* Character = ForPC ? Cast<ACPlayerCharacter>(ForPC->GetPawn()) : nullptr;
	if (!Character || Character->GetAlive() || !HasAuthority())
	{
		return false;
	}

	if (UsesRegionFlow() && GetCurrentRegion() && !bRegionResetPending)
	{
		BeginRegionReset(0.0f);
		return true;
	}

	// 无区域配置的旧地图保留出生点复活
	if (AActor* StartSpot = FindPlayerStart(ForPC))
	{
		Character->RespawnAtTransform(StartSpot->GetActorTransform());
		return true;
	}
	return false;
}

void ACGameMode::BeginMatch()
{
	if (!HasAuthority())
	{
		return;
	}

	ACGameState* MatchGS = GetMatchState();
	const EMatchPhase Phase = MatchGS ? MatchGS->GetMatchPhase() : EMatchPhase::WaitingForPlayers;
	// BossIntro → 开战是入场 CG 播完/被跳过的正常收口路径
	if (!MatchGS || (Phase != EMatchPhase::WaitingForPlayers && Phase != EMatchPhase::BossIntro))
	{
		return;
	}

	// 区域模式（Single / Coop）用入场 CG 替代倒计时：CG 结束或无 CG 进圈后直接开战，
	// 避免视角已还给玩家但 Boss 仍因倒计时冻结；仅 PvP（!UsesRegionFlow()）保留倒计时
	if (UsesRegionFlow())
	{
		MatchGS->SetCountdownSeconds(0);
		GetWorld()->GetTimerManager().ClearTimer(CountdownTimerHandle);
		StartCombat();
		return;
	}

	MatchGS->SetCountdownSeconds(FMath::Max(1, FMath::CeilToInt(CountdownDuration)));
	MatchGS->SetMatchPhase(EMatchPhase::Countdown);
	GetWorld()->GetTimerManager().SetTimer(
		CountdownTimerHandle,
		FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			UpdateCountdown();
		}),
		1.0f,
		true);

	UE_LOG(LogTemp, Display, TEXT("[Region] 区域 %d 开战倒计时 %d 秒"), CurrentRegionIndex, MatchGS->GetCountdownSeconds());
}

bool ACGameMode::TryBeginBossIntro()
{
	const FRegionInfo* Region = GetCurrentRegion();
	ACGameState* MatchGS = GetMatchState();
	if (!HasAuthority() || !Region || !MatchGS)
	{
		return false;
	}

	// 无编队 Boss 或未配入场序列不演出（Boss 入场 CG）；时长取序列播放区间（帧号按 Tick 分辨率换算秒），
	// 相机运镜与演出内容由各端本地序列播放承接（见 ACPlayerController::SetBossIntroViewing）
	const ACCoopRegion* RegionActor = Region->Region.Get();
	const ULevelSequence* IntroSequence = RegionActor ? RegionActor->GetIntroSequence() : nullptr;
	float Duration = 0.0f;
	if (IntroSequence && IntroSequence->GetMovieScene())
	{
		const UMovieScene* MovieScene = IntroSequence->GetMovieScene();
		const TRange<FFrameNumber> PlaybackRange = MovieScene->GetPlaybackRange();
		if (!PlaybackRange.IsEmpty())
		{
			const double TickRate = MovieScene->GetTickResolution().AsDecimal();
			Duration = static_cast<float>((PlaybackRange.GetUpperBoundValue().Value - PlaybackRange.GetLowerBoundValue().Value) / TickRate);
		}
	}
	if (Duration <= 0.0f || MatchGS->GetBossEnemies().IsEmpty())
	{
		return false;
	}

	MatchGS->SetMatchPhase(EMatchPhase::BossIntro);

	GetWorld()->GetTimerManager().SetTimer(
		BossIntroTimerHandle,
		FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			EndBossIntro();
		}),
		FMath::Max(0.1f, Duration),
		false);

	UE_LOG(LogTemp, Display, TEXT("[Region] 区域 %d 首进：Boss 入场 CG %.1f 秒（序列 %s，可 ActionDemo.SkipIntro 跳过）"),
		CurrentRegionIndex, Duration, *IntroSequence->GetName());
	return true;
}

void ACGameMode::EndBossIntro()
{
	ACGameState* MatchGS = GetMatchState();
	if (!MatchGS || MatchGS->GetMatchPhase() != EMatchPhase::BossIntro)
	{
		return;
	}

	GetWorld()->GetTimerManager().ClearTimer(BossIntroTimerHandle);
	UE_LOG(LogTemp, Display, TEXT("[Region] 区域 %d 入场 CG 结束，开始战斗"), CurrentRegionIndex);

	// 阶段切 InProgress 的广播让各端恢复视角与输入并停掉本地序列播放（见 ACPlayerController::HandleMatchPhaseChanged）
	BeginMatch();
}

void ACGameMode::SkipBossIntro()
{
	if (!HasAuthority())
	{
		return;
	}

	ACGameState* MatchGS = GetMatchState();
	if (!MatchGS || MatchGS->GetMatchPhase() != EMatchPhase::BossIntro)
	{
		return;
	}

	UE_LOG(LogTemp, Display, TEXT("[Region] 区域 %d 入场 CG 被跳过"), CurrentRegionIndex);
	EndBossIntro();
}

void ACGameMode::CacheRegions()
{
	Regions.Reset();
	CurrentRegionIndex = 0;
	bRegionEnemiesClaimed = false;

	TArray<ACCoopRegion*> Found;
	for (TActorIterator<ACCoopRegion> It(GetWorld()); It; ++It)
	{
		Found.Add(*It);
	}
	Found.Sort([](const ACCoopRegion& A, const ACCoopRegion& B) { return A.GetRegionIndex() < B.GetRegionIndex(); });

	for (ACCoopRegion* Region : Found)
	{
		if (!Region)
		{
			continue;
		}

		FRegionInfo Info;
		Info.Region = Region;
		Info.ArenaCenter = Region->GetArenaCenter();
		Info.ArenaRadius = Region->GetArenaRadius();
		Info.ReviveSpawn = Region->GetReviveTransform();
		Regions.Add(Info);
	}

	UE_LOG(LogTemp, Display, TEXT("[Region] 已加载 %d 个区域"), Regions.Num());
}

const ACGameMode::FRegionInfo* ACGameMode::GetCurrentRegion() const
{
	return Regions.IsValidIndex(CurrentRegionIndex) ? &Regions[CurrentRegionIndex] : nullptr;
}

bool ACGameMode::AreArenaPlayersReady() const
{
	const FRegionInfo* Region = GetCurrentRegion();
	if (!Region)
	{
		return false;
	}

	const float RadiusSq = FMath::Square(Region->ArenaRadius);
	int32 ReadyPlayers = 0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const ACPlayerState* PS = PC ? Cast<ACPlayerState>(PC->PlayerState) : nullptr;
		if (!PC || !PS)
		{
			continue;
		}
		if (PC->IsInState(NAME_Spectating))
		{
			continue;
		}

		const UAbilitySystemComponent* ASC = PS->GetAbilitySystemComponent();
		if (!ASC || ASC->HasMatchingGameplayTag(CTags::Status::Dead))
		{
			continue;
		}

		const APawn* Pawn = PC->GetPawn();
		if (!Pawn)
		{
			continue;
		}

		++ReadyPlayers;
		if (FVector::DistSquared2D(Pawn->GetActorLocation(), Region->ArenaCenter) > RadiusSq)
		{
			return false;
		}
	}

	return ReadyPlayers > 0;
}

void ACGameMode::CheckArenaEnter()
{
	if (!HasAuthority() || !UsesRegionFlow() || Regions.IsEmpty() || bRegionResetPending)
	{
		return;
	}

	PushRegionResetCountdown();

	ACGameState* MatchGS = GetMatchState();
	if (!MatchGS || MatchGS->GetMatchPhase() != EMatchPhase::WaitingForPlayers)
	{
		return;
	}

	if (!AreArenaPlayersReady())
	{
		return;
	}

	MatchGS->SetReplicatedRegionIndex(CurrentRegionIndex);
	if (!MatchGS->IsRegionContentLoaded(CurrentRegionIndex))
	{
		return;
	}

	if (!bRegionEnemiesClaimed && !ClaimRegionEnemies())
	{
		return;
	}

	// 首进区域且配置了入场演出：进入 BossIntro 阶段（各端锁输入/切 CG 视角），播完或被跳过后直接开战；
	// 区域失败重载重打与重进不重播（IntroPlayedRegions）；未配置演出/无编队 Boss 直接开战
	if (!IntroPlayedRegions.Contains(CurrentRegionIndex) && TryBeginBossIntro())
	{
		IntroPlayedRegions.Add(CurrentRegionIndex);
		return;
	}

	UE_LOG(LogTemp, Display, TEXT("[Region] 玩家进入区域 %d 开战区，自动开局"), CurrentRegionIndex);
	BeginMatch();
}

TArray<ACBaseEnemyCharacter*> ACGameMode::FindRegionEnemies(const FRegionInfo& Region) const
{
	TArray<ACBaseEnemyCharacter*> Result;
	const ACCoopRegion* RegionActor = Region.Region.Get();
	if (!RegionActor)
	{
		return Result;
	}

	const ACGameState* MatchGS = GetMatchState();
	const ULevel* RegionLevel = MatchGS ? MatchGS->GetRegionStreamingLevel(RegionActor->GetRegionIndex()) : nullptr;
	const ULevel* PersistentLevel = GetWorld()->PersistentLevel;
	for (TActorIterator<ACBaseEnemyCharacter> It(GetWorld()); It; ++It)
	{
		ACBaseEnemyCharacter* Enemy = *It;
		const UAbilitySystemComponent* ASC = Enemy ? Enemy->GetAbilitySystemComponent() : nullptr;
		if (!ASC || ASC->HasMatchingGameplayTag(CTags::Status::Dead))
		{
			continue;
		}

		// 同时流送了多个区域时，按实际实例认领。标签和距离用于主关卡摆位。
		const ULevel* EnemyLevel = Enemy->GetLevel();
		if ((RegionLevel && EnemyLevel == RegionLevel)
			|| (EnemyLevel == PersistentLevel && RegionActor->ContainsEnemy(Enemy)))
		{
			Result.Add(Enemy);
		}
	}
	return Result;
}

bool ACGameMode::ClaimRegionEnemies()
{
	const FRegionInfo* Region = GetCurrentRegion();
	if (!Region || bRegionEnemiesClaimed)
	{
		return false;
	}

	ClearRegionEnemyRegistry(false);

	TArray<ACBaseEnemyCharacter*> Enemies = FindRegionEnemies(*Region);
	TArray<ACBossEnemy*> Bosses;
	TArray<ACBaseEnemyCharacter*> RegisteredBosses;
	if (Enemies.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("[Region] 区域 %d 未认领到任何预置敌人（请把敌人摆进 RegionLevel 或区域认领圈内）"), CurrentRegionIndex);
		return false;
	}

	for (ACBaseEnemyCharacter* Enemy : Enemies)
	{
		ACBossEnemy* Boss = Cast<ACBossEnemy>(Enemy);
		const bool bBoss = Boss != nullptr;
		if (bBoss)
		{
			Bosses.Add(Boss);
			RegisteredBosses.Add(Boss);
		}

		Enemy->SetAwaitBattle(true);

		FRegionEnemyBinding Binding;
		Binding.Enemy = Enemy;
		Binding.bBoss = bBoss;
		if (UAbilitySystemComponent* ASC = Enemy->GetAbilitySystemComponent())
		{
			Binding.Handle = ASC->RegisterGameplayTagEvent(CTags::Status::Dead, EGameplayTagEventType::NewOrRemoved)
				.AddLambda([WeakSelf = TWeakObjectPtr<ACGameMode>(this), EnemyWeak = TWeakObjectPtr<ACBaseEnemyCharacter>(Enemy)](const FGameplayTag Tag, int32 NewCount)
				{
					if (ACGameMode* Self = WeakSelf.Get())
					{
						Self->HandleRegionEnemyDiedInternal(EnemyWeak, Tag, NewCount);
					}
				});
		}
		RegionEnemies.Add(Binding);
	}

	HandleRegionEnemiesClaimed(Enemies, Bosses);
	if (ACGameState* MatchGS = GetMatchState())
	{
		MatchGS->SetBossEnemies(RegisteredBosses);
	}

	bRegionEnemiesClaimed = true;
	UE_LOG(LogTemp, Display, TEXT("[Region] 区域 %d 已认领预置敌人 %d 只（Boss %d 只）"), CurrentRegionIndex, Enemies.Num(), Bosses.Num());
	return true;
}

void ACGameMode::ReleaseRegionEnemies()
{
	for (const FRegionEnemyBinding& Binding : RegionEnemies)
	{
		if (ACBaseEnemyCharacter* Enemy = Binding.Enemy.Get())
		{
			Enemy->SetAwaitBattle(false);
		}
	}
}

void ACGameMode::ClearRegionEnemyRegistry(const bool bReleaseAlive)
{
	for (const FRegionEnemyBinding& Binding : RegionEnemies)
	{
		ACBaseEnemyCharacter* Enemy = Binding.Enemy.Get();
		if (!Enemy)
		{
			continue;
		}

		if (Binding.Handle.IsValid())
		{
			if (UAbilitySystemComponent* ASC = Enemy->GetAbilitySystemComponent())
			{
				ASC->UnregisterGameplayTagEvent(Binding.Handle, CTags::Status::Dead, EGameplayTagEventType::NewOrRemoved);
			}
		}

		if (bReleaseAlive && Enemy->GetAlive())
		{
			Enemy->SetAwaitBattle(false);
		}
	}

	RegionEnemies.Reset();
	bRegionEnemiesClaimed = false;
	if (ACGameState* MatchGS = GetMatchState())
	{
		MatchGS->SetBossEnemies({});
	}
}

void ACGameMode::StartCombat()
{
	if (!HasAuthority())
	{
		return;
	}

	// 先切 InProgress 再解冻敌人：从 BossIntro 直切开战时，ReleaseRegionEnemies() 会同步
	// 重启行为树并立即触发 UpdateKeyInfo → CanDamage()；若此时阶段仍是 BossIntro 会被双硬闸拦截，
	// 导致黑板写空掉进 BTTask_Wait(5s) 罚站 5 秒
	if (ACGameState* MatchGS = GetMatchState())
	{
		MatchGS->SetMatchPhase(EMatchPhase::InProgress);
	}
	ReleaseRegionEnemies();
	UE_LOG(LogTemp, Display, TEXT("[Region] 区域 %d 战斗开始"), CurrentRegionIndex);
}

void ACGameMode::UpdateCountdown()
{
	ACGameState* MatchGS = GetMatchState();
	if (!MatchGS)
	{
		return;
	}

	const int32 Remaining = MatchGS->GetCountdownSeconds() - 1;
	if (Remaining > 0)
	{
		MatchGS->SetCountdownSeconds(Remaining);
		return;
	}

	MatchGS->SetCountdownSeconds(0);
	GetWorld()->GetTimerManager().ClearTimer(CountdownTimerHandle);
	StartCombat();
}

void ACGameMode::HandlePlayerDeath(ACPlayerState* DeadPlayer)
{
	const EMatchPhase Phase = GetMatchState() ? GetMatchState()->GetMatchPhase() : EMatchPhase::WaitingForPlayers;
	if (!UsesRegionFlow() || (Phase != EMatchPhase::InProgress && Phase != EMatchPhase::Countdown))
	{
		return;
	}

	// Single 等死亡 UI 倒计时结束后请求区域重置；Coop 全灭即自动走区域失败流程
	if (GetMatchMode() != EMatchMode::Single && AreAllPlayersDead())
	{
		BeginRegionReset(GetRegionResetDelay());
	}
}

void ACGameMode::BeginRegionReset(const float Delay)
{
	if (!HasAuthority() || bRegionResetPending)
	{
		return;
	}

	bRegionResetPending = true;
	GetWorld()->GetTimerManager().ClearTimer(CountdownTimerHandle);
	RegionResetTotalDuration = FMath::Max(Delay, 0.0f);
	RegionResetEndTime = GetWorld()->GetTimeSeconds() + RegionResetTotalDuration;

	if (ACGameState* MatchGS = GetMatchState())
	{
		MatchGS->SetMatchPhase(EMatchPhase::CoopDefeat);
	}
	PushRegionResetCountdown();

	FTimerManager& TimerManager = GetWorld()->GetTimerManager();
	const FTimerDelegate ResetRegion = FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		ResetCurrentRegion();
	});
	if (RegionResetTotalDuration > 0.0f)
	{
		TimerManager.SetTimer(RegionResetTimerHandle, ResetRegion, RegionResetTotalDuration, false);
	}
	else
	{
		// SetTimer with a zero rate clears the timer. Single-player revival resets on the next tick.
		RegionResetTimerHandle = TimerManager.SetTimerForNextTick(ResetRegion);
	}

	UE_LOG(LogTemp, Display, TEXT("[Region] 区域 %d 重置开始，%.1f 秒后重载"), CurrentRegionIndex, RegionResetTotalDuration);
}

void ACGameMode::PushRegionResetCountdown()
{
	if (RegionResetEndTime <= 0.0)
	{
		return;
	}

	const float Remaining = FMath::Max(0.0f, static_cast<float>(RegionResetEndTime - GetWorld()->GetTimeSeconds()));
	if (ACGameState* MatchGS = GetMatchState())
	{
		MatchGS->SetRegionResetCountdown(Remaining, RegionResetTotalDuration);
	}
}

void ACGameMode::ResetCurrentRegion()
{
	if (!bRegionResetPending)
	{
		return;
	}

	GetWorld()->GetTimerManager().ClearTimer(RegionResetTimerHandle);
	ClearRegionEnemyRegistry(false);

	RegionResetEndTime = 0.0;
	if (ACGameState* MatchGS = GetMatchState())
	{
		MatchGS->SetRegionResetCountdown(0.0f, 0.0f);
		MatchGS->ReloadRegion(CurrentRegionIndex);
	}

	GetWorld()->GetTimerManager().SetTimer(
		RegionResetPollTimerHandle,
		FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			FinishRegionResetWhenLoaded();
		}),
		0.25f,
		true);
}

void ACGameMode::FinishRegionResetWhenLoaded()
{
	if (!bRegionResetPending)
	{
		GetWorld()->GetTimerManager().ClearTimer(RegionResetPollTimerHandle);
		return;
	}

	ACGameState* MatchGS = GetMatchState();
	if (!MatchGS || !MatchGS->IsRegionContentLoaded(CurrentRegionIndex))
	{
		return;
	}

	GetWorld()->GetTimerManager().ClearTimer(RegionResetPollTimerHandle);
	bRegionResetPending = false;

	if (!ClaimRegionEnemies())
	{
		UE_LOG(LogTemp, Error, TEXT("[Region] 区域 %d 重载后没有可用敌人，已回到等待阶段"), CurrentRegionIndex);
	}

	if (const FRegionInfo* Region = GetCurrentRegion())
	{
		const FTransform ReviveTransform = Region->Region.IsValid()
			? Region->Region->GetReviveTransform()
			: Region->ReviveSpawn;
		ReviveDeadPlayersAt(ReviveTransform);
	}

	if (MatchGS)
	{
		MatchGS->SetMatchPhase(EMatchPhase::WaitingForPlayers);
	}
}

void ACGameMode::HandleRegionEnemyDiedInternal(TWeakObjectPtr<ACBaseEnemyCharacter> EnemyWeak, const FGameplayTag Tag, int32 NewCount)
{
	if (NewCount <= 0 || !HasAuthority())
	{
		return;
	}

	ACBaseEnemyCharacter* Enemy = EnemyWeak.Get();
	if (!Enemy)
	{
		return;
	}

	bool bBoss = false;
	for (FRegionEnemyBinding& Binding : RegionEnemies)
	{
		if (Binding.Enemy != EnemyWeak)
		{
			continue;
		}

		bBoss = Binding.bBoss;
		if (Binding.Handle.IsValid())
		{
			if (UAbilitySystemComponent* ASC = Enemy->GetAbilitySystemComponent())
			{
				ASC->UnregisterGameplayTagEvent(Binding.Handle, CTags::Status::Dead, EGameplayTagEventType::NewOrRemoved);
			}
			Binding.Handle = FDelegateHandle();
		}
		break;
	}

	HandleRegionEnemyDied(Enemy, bBoss);

	for (const FRegionEnemyBinding& Binding : RegionEnemies)
	{
		const ACBaseEnemyCharacter* AliveEnemy = Binding.Enemy.Get();
		const UAbilitySystemComponent* ASC = AliveEnemy ? AliveEnemy->GetAbilitySystemComponent() : nullptr;
		if (ASC && !ASC->HasMatchingGameplayTag(CTags::Status::Dead))
		{
			return;
		}
	}

	HandleRegionCleared();
}

void ACGameMode::HandleRegionCleared()
{
	ClearRegionEnemyRegistry(false);

	ACGameState* MatchGS = GetMatchState();
	if (const FRegionInfo* Region = GetCurrentRegion(); MatchGS && Region && Region->Region.IsValid())
	{
		MatchGS->MarkRegionCleared(Region->Region->GetRegionIndex());
	}

	if (CurrentRegionIndex >= Regions.Num() - 1)
	{
		if (const FRegionInfo* Region = GetCurrentRegion())
		{
			const FTransform ReviveTransform = Region->Region.IsValid()
				? Region->Region->GetReviveTransform()
				: Region->ReviveSpawn;
			ReviveDeadPlayersAt(ReviveTransform);
		}
		FinishMatch(GetMatchMode() == EMatchMode::Single ? EMatchPhase::SingleVictory : EMatchPhase::CoopVictory);
		return;
	}

	if (const FRegionInfo* Region = GetCurrentRegion())
	{
		const FTransform ReviveTransform = Region->Region.IsValid()
			? Region->Region->GetReviveTransform()
			: Region->ReviveSpawn;
		ReviveDeadPlayersAt(ReviveTransform);
	}

	RegionResetEndTime = 0.0;
	if (MatchGS)
	{
		MatchGS->SetRegionResetCountdown(0.0f, 0.0f);
	}

	UE_LOG(LogTemp, Display, TEXT("[Region] 区域 %d 通关，推进到区域 %d"), CurrentRegionIndex, CurrentRegionIndex + 1);
	++CurrentRegionIndex;

	if (MatchGS)
	{
		MatchGS->SetMatchPhase(EMatchPhase::WaitingForPlayers);
		MatchGS->SetPreloadedRegionIndex(CurrentRegionIndex);
	}
}

void ACGameMode::ReviveDeadPlayersAt(const FTransform& SpawnTransform)
{
	struct FReviveEntry
	{
		APlayerController* PC = nullptr;
		ACPlayerState* PS = nullptr;
		UAbilitySystemComponent* ASC = nullptr;
	};

	TArray<FReviveEntry> Dead;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		ACPlayerState* PS = PC ? Cast<ACPlayerState>(PC->PlayerState) : nullptr;
		UAbilitySystemComponent* ASC = PS ? PS->GetAbilitySystemComponent() : nullptr;
		if (!PC || !PS || !ASC || !ASC->HasMatchingGameplayTag(CTags::Status::Dead))
		{
			continue;
		}
		Dead.Add({PC, PS, ASC});
	}

	if (Dead.IsEmpty())
	{
		return;
	}

	for (FReviveEntry& Entry : Dead)
	{
		Entry.PS->SetIsSpectator(false);
		Entry.PS->SetIsOnlyASpectator(false);
	}

	const FVector Side = SpawnTransform.GetRotation().RotateVector(FVector::RightVector);
	constexpr float SlotSpacing = 160.0f;
	for (int32 Index = 0; Index < Dead.Num(); ++Index)
	{
		FReviveEntry& Entry = Dead[Index];
		APlayerController* PC = Entry.PC;

		FTransform SlotTransform = SpawnTransform;
		SlotTransform.AddToTranslation(Side * ((Index - (Dead.Num() - 1) * 0.5f) * SlotSpacing));

		ACPlayerCharacter* Character = Cast<ACPlayerCharacter>(PC->GetPawn());
		if (!Character)
		{
			Character = Cast<ACPlayerCharacter>(Entry.ASC->GetAvatarActor());
			if (Character)
			{
				PC->Possess(Character);
				PC->ChangeState(NAME_Playing);
				PC->ClientGotoState(NAME_Playing);
			}
		}

		if (Character)
		{
			Character->RespawnAtTransform(SlotTransform);
			UE_LOG(LogTemp, Display, TEXT("[Region] %s 检查点复活（槽位 %d/%d）"), *GetNameSafe(Character), Index + 1, Dead.Num());
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("[Region] 检查点复活失败：找不到 %s 的角色"), *GetNameSafe(PC));
		}
	}
}

void ACGameMode::FinishMatch(EMatchPhase ResultPhase, APlayerState* Winner)
{
	ACGameState* MatchGS = GetMatchState();
	if (!HasAuthority() || !MatchGS)
	{
		return;
	}

	const EMatchPhase Current = MatchGS->GetMatchPhase();
	if (Current == EMatchPhase::CoopVictory || Current == EMatchPhase::CoopDefeat
		|| Current == EMatchPhase::PvpFinished || Current == EMatchPhase::SingleVictory)
	{
		return;
	}

	GetWorld()->GetTimerManager().ClearTimer(CountdownTimerHandle);
	MatchGS->SetWinnerPlayerState(Winner);
	MatchGS->SetMatchPhase(ResultPhase);
	UE_LOG(LogTemp, Display, TEXT("[Match] 对局结束：%d"), static_cast<int32>(ResultPhase));
}

bool ACGameMode::AreAllPlayersDead() const
{
	if (!GameState || GameState->PlayerArray.IsEmpty())
	{
		return false;
	}

	for (const APlayerState* PS : GameState->PlayerArray)
	{
		const ACPlayerState* CPS = Cast<ACPlayerState>(PS);
		const UAbilitySystemComponent* ASC = CPS ? CPS->GetAbilitySystemComponent() : nullptr;
		if (!ASC || !ASC->HasMatchingGameplayTag(CTags::Status::Dead))
		{
			return false;
		}
	}
	return true;
}

ACGameState* ACGameMode::GetMatchState() const
{
	return GetGameState<ACGameState>();
}

void ACGameMode::RegisterDeathListener(APlayerController* PC)
{
	ACPlayerState* PS = PC ? PC->GetPlayerState<ACPlayerState>() : nullptr;
	UAbilitySystemComponent* ASC = PS ? PS->GetAbilitySystemComponent() : nullptr;
	if (!PC || !ASC)
	{
		return;
	}

	if (const FDelegateHandle* Existing = DeathDelegateHandles.Find(PC); Existing && Existing->IsValid())
	{
		ASC->UnregisterGameplayTagEvent(*Existing, CTags::Status::Dead, EGameplayTagEventType::NewOrRemoved);
	}

	TWeakObjectPtr<ACPlayerState> PSWeak(PS);
	const FDelegateHandle Handle = ASC->RegisterGameplayTagEvent(CTags::Status::Dead, EGameplayTagEventType::NewOrRemoved)
		.AddLambda([WeakSelf = TWeakObjectPtr<ACGameMode>(this), PSWeak](const FGameplayTag Tag, int32 NewCount)
		{
			if (ACGameMode* Self = WeakSelf.Get())
			{
				Self->HandleDeadTagChanged(PSWeak, Tag, NewCount);
			}
		});
	DeathDelegateHandles.Add(PC, Handle);
}

void ACGameMode::HandleDeadTagChanged(TWeakObjectPtr<ACPlayerState> DeadPlayerPS, const FGameplayTag Tag, int32 NewCount)
{
	if (NewCount <= 0 || !HasAuthority())
	{
		return;
	}

	if (ACPlayerState* PS = DeadPlayerPS.Get())
	{
		UE_LOG(LogTemp, Display, TEXT("[Region] 玩家 %s 倒下"), *PS->GetPlayerName());
		HandlePlayerDeath(PS);
	}
}
