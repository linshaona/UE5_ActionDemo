// make by linshao

#include "Network/CMatchGameMode.h"

#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "GameplayTags/Tags.h"
#include "AbilitySystemComponent.h"
#include "Player/CPlayerState.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ACMatchGameMode::ACMatchGameMode()
{
	// 对局统一使用 C++ 框架类；Pawn / PlayerController 使用项目 BP 资产（网格体、动画与输入映射配置在 BP 上）
	GameStateClass = ACGameState::StaticClass();
	PlayerStateClass = ACPlayerState::StaticClass();

	static ConstructorHelpers::FClassFinder<APawn> PlayerPawnFinder(TEXT("/Game/ActionDemo/Character/Player/BP_PlayerCharacter"));
	if (PlayerPawnFinder.Succeeded())
	{
		DefaultPawnClass = PlayerPawnFinder.Class;
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[ACMatchGameMode] 未找到 BP_PlayerCharacter，回落 C++ ACPlayerCharacter（无外观与输入配置，将无法正常游玩）"));
	}

	static ConstructorHelpers::FClassFinder<APlayerController> PlayerControllerFinder(TEXT("/Game/ActionDemo/Games/BP_PlayerController"));
	if (PlayerControllerFinder.Succeeded())
	{
		PlayerControllerClass = PlayerControllerFinder.Class;
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[ACMatchGameMode] 未找到 BP_PlayerController，回落 C++ 类（输入映射为空，将无法正常游玩）"));
	}
}

void ACMatchGameMode::InitGameState()
{
	Super::InitGameState();

	if (ACGameState* MatchGS = Cast<ACGameState>(GameState))
	{
		MatchGS->SetMatchMode(GetMatchMode());
	}
}

void ACMatchGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	if (!ErrorMessage.IsEmpty())
	{
		return;
	}

	// 限人数：PvP 2 人 / 协作 4 人（GetNumPlayers 在 PreLogin 阶段不含本次加入者）
	if (GetNumPlayers() >= GetMatchMaxPlayers())
	{
		ErrorMessage = FString::Printf(TEXT("服务器已满员（%d/%d）"), GetMatchMaxPlayers(), GetMatchMaxPlayers());
	}
}

void ACMatchGameMode::PostLogin(APlayerController* NewPlayer)
{
	// 1. 先分队：初始出生点的选择（ChoosePlayerStart）依赖 TeamId
	AssignTeamId(NewPlayer);

	// 2. 引擎默认登录流程：创建初始 Pawn（走 ChoosePlayerStart → PossessedBy 初始化 GAS）
	Super::PostLogin(NewPlayer);

	// 3. 监听死亡：PlayerState ASC 上 Status.Dead 标签出现即视为倒下
	RegisterDeathListener(NewPlayer);

	// 4. 满员自动开局（PvP）
	if (bAutoBeginWhenFull)
	{
		if (const ACGameState* MatchGS = GetMatchState();
			MatchGS && MatchGS->GetMatchPhase() == EMatchPhase::WaitingForPlayers
			&& GetNumPlayers() >= GetMatchMaxPlayers())
		{
			BeginMatch();
		}
	}
}

void ACMatchGameMode::Logout(AController* Exiting)
{
	Super::Logout(Exiting);

	APlayerController* PC = Cast<APlayerController>(Exiting);
	if (!PC)
	{
		return;
	}

	// 解绑死亡监听
	if (ACPlayerState* PS = PC->GetPlayerState<ACPlayerState>())
	{
		if (UAbilitySystemComponent* ASC = PS->GetAbilitySystemComponent())
		{
			if (const FDelegateHandle* Handle = DeathDelegateHandles.Find(PC))
			{
				// UE5.8 参数顺序：(Handle, Tag, EventType)
				ASC->UnregisterGameplayTagEvent(*Handle, CTags::Status::Dead, EGameplayTagEventType::NewOrRemoved);
			}
		}
	}
	DeathDelegateHandles.Remove(PC);

	// 取消待重生
	if (FTimerHandle* Timer = PendingRespawnTimers.Find(PC))
	{
		GetWorld()->GetTimerManager().ClearTimer(*Timer);
	}
	PendingRespawnTimers.Remove(PC);

	// PvP 对局中一方退出：剩余玩家直接获胜
	if (const ACGameState* MatchGS = GetMatchState();
		MatchGS && MatchGS->GetMatchMode() == EMatchMode::PvP && MatchGS->GetMatchPhase() == EMatchPhase::InProgress)
	{
		APlayerState* Winner = nullptr;
		for (APlayerState* PS : GameState->PlayerArray)
		{
			if (PS != PC->PlayerState && Cast<APlayerController>(PS->GetOwner()))
			{
				Winner = PS;
				break;
			}
		}
		FinishMatch(EMatchPhase::PvpFinished, Winner);
	}
}

AActor* ACMatchGameMode::FindPlayerStart_Implementation(AController* Player, const FString& IncomingName)
{
	// 队伍出生点标签优先（PvP_A / PvP_B 等）；找不到或未声明时回落引擎默认
	if (const ACPlayerState* PS = Cast<ACPlayerState>(Player ? Player->PlayerState : nullptr))
	{
		const FName SpawnTag = GetSpawnPointTagForTeam(PS->GetTeamId());
		if (SpawnTag != NAME_None)
		{
			for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
			{
				if (It->PlayerStartTag == SpawnTag)
				{
					return *It;
				}
			}
			UE_LOG(LogTemp, Warning, TEXT("[ACMatchGameMode] 地图中没有标签为 [%s] 的 PlayerStart，回落默认出生点"), *SpawnTag.ToString());
		}
	}

	return Super::FindPlayerStart_Implementation(Player, IncomingName);
}

// -------------------------------------------------------------------
// 开局流程
// -------------------------------------------------------------------

void ACMatchGameMode::BeginMatch()
{
	if (!HasAuthority())
	{
		return;
	}

	ACGameState* MatchGS = GetMatchState();
	if (!MatchGS || MatchGS->GetMatchPhase() != EMatchPhase::WaitingForPlayers)
	{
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

	UE_LOG(LogTemp, Display, TEXT("[Match] 开局倒计时 %d 秒"), MatchGS->GetCountdownSeconds());
}

void ACMatchGameMode::UpdateCountdown()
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

void ACMatchGameMode::StartCombat()
{
	if (!HasAuthority())
	{
		return;
	}

	if (ACGameState* MatchGS = GetMatchState())
	{
		MatchGS->SetMatchPhase(EMatchPhase::InProgress);
	}
	UE_LOG(LogTemp, Display, TEXT("[Match] 战斗开始"));
}

void ACMatchGameMode::FinishMatch(EMatchPhase ResultPhase, APlayerState* Winner)
{
	ACGameState* MatchGS = GetMatchState();
	if (!HasAuthority() || !MatchGS)
	{
		return;
	}

	// 幂等：对局已出结果时忽略后续结算（如同时倒地触发的重复判负）
	const EMatchPhase Current = MatchGS->GetMatchPhase();
	if (Current == EMatchPhase::CoopVictory || Current == EMatchPhase::CoopDefeat || Current == EMatchPhase::PvpFinished)
	{
		return;
	}

	GetWorld()->GetTimerManager().ClearTimer(CountdownTimerHandle);
	for (auto& Pair : PendingRespawnTimers)
	{
		GetWorld()->GetTimerManager().ClearTimer(Pair.Value);
	}
	PendingRespawnTimers.Empty();

	MatchGS->SetWinnerPlayerState(Winner);
	MatchGS->SetMatchPhase(ResultPhase);
	UE_LOG(LogTemp, Display, TEXT("[Match] 对局结束：%d"), static_cast<int32>(ResultPhase));
}

// -------------------------------------------------------------------
// 死亡与重生
// -------------------------------------------------------------------

void ACMatchGameMode::ScheduleRespawn(APlayerController* PC)
{
	if (!HasAuthority() || !PC)
	{
		return;
	}

	// 防重：玩家倒下到重生期间只挂一个定时器
	if (PendingRespawnTimers.Contains(PC))
	{
		return;
	}

	TWeakObjectPtr<APlayerController> PCWeak(PC);
	FTimerHandle Handle;
	GetWorld()->GetTimerManager().SetTimer(
		Handle,
		FTimerDelegate::CreateWeakLambda(this, [this, PCWeak]()
		{
			ExecuteRespawn(PCWeak);
		}),
		RespawnDelay,
		false);
	PendingRespawnTimers.Add(PC, Handle);
}

void ACMatchGameMode::ExecuteRespawn(TWeakObjectPtr<APlayerController> PCWeak)
{
	APlayerController* PC = PCWeak.Get();
	if (PC)
	{
		PendingRespawnTimers.Remove(PC);
	}

	if (!PC || !HasAuthority())
	{
		return;
	}

	// 对局已出结果：不再重生
	if (const ACGameState* MatchGS = GetMatchState();
		MatchGS && MatchGS->GetMatchPhase() != EMatchPhase::InProgress)
	{
		return;
	}

	// 清除死亡状态：ASC 挂在 PlayerState 上跨 pawn 存活，Status.Dead 必须显式清除
	if (ACPlayerState* PS = PC->GetPlayerState<ACPlayerState>())
	{
		PS->ResetForRespawn();
	}

	// RestartPlayer 会销毁旧 pawn 并按 ChoosePlayerStart 重新生成（新 pawn 的 PossessedBy 重新初始化 GAS）
	RestartPlayer(PC);
	UE_LOG(LogTemp, Display, TEXT("[Match] 玩家 %s 已重生"), *GetNameSafe(PC));
}

bool ACMatchGameMode::AreAllPlayersDead() const
{
	if (!GameState || GameState->PlayerArray.Num() == 0)
	{
		return false;
	}

	for (const APlayerState* PS : GameState->PlayerArray)
	{
		const ACPlayerState* CPS = Cast<ACPlayerState>(PS);
		const UAbilitySystemComponent* ASC = CPS ? CPS->GetAbilitySystemComponent() : nullptr;
		if (!ASC || !ASC->HasMatchingGameplayTag(CTags::Status::Dead))
		{
			return false; // 还有人活着
		}
	}
	return true;
}

ACGameState* ACMatchGameMode::GetMatchState() const
{
	return GetGameState<ACGameState>();
}

// -------------------------------------------------------------------
// 私有辅助
// -------------------------------------------------------------------

void ACMatchGameMode::AssignTeamId(APlayerController* PC)
{
	ACPlayerState* PS = PC ? PC->GetPlayerState<ACPlayerState>() : nullptr;
	if (!PS)
	{
		return;
	}

	// 本玩家的序号：协作全员 0 队；PvP 按加入顺序交替 0/1
	const int32 PlayerIndex = GameState ? GameState->PlayerArray.IndexOfByKey(PS) : 0;
	PS->SetTeamId(GetMatchMode() == EMatchMode::PvP ? (PlayerIndex % 2) : 0);
}

void ACMatchGameMode::RegisterDeathListener(APlayerController* PC)
{
	ACPlayerState* PS = PC ? PC->GetPlayerState<ACPlayerState>() : nullptr;
	UAbilitySystemComponent* ASC = PS ? PS->GetAbilitySystemComponent() : nullptr;
	if (!ASC)
	{
		return;
	}

	TWeakObjectPtr<ACPlayerState> PSWeak(PS);
	const FDelegateHandle Handle = ASC->RegisterGameplayTagEvent(CTags::Status::Dead, EGameplayTagEventType::NewOrRemoved)
		.AddLambda([WeakSelf = TWeakObjectPtr<ACMatchGameMode>(this), PSWeak](const FGameplayTag Tag, int32 NewCount)
		{
			if (ACMatchGameMode* Self = WeakSelf.Get())
			{
				Self->HandleDeadTagChanged(PSWeak, Tag, NewCount);
			}
		});
	DeathDelegateHandles.Add(PC, Handle);
}

void ACMatchGameMode::HandleDeadTagChanged(TWeakObjectPtr<ACPlayerState> DeadPlayerPS, const FGameplayTag Tag, int32 NewCount)
{
	// 只关心死亡标签出现（NewCount > 0）
	if (NewCount <= 0 || !HasAuthority())
	{
		return;
	}

	if (ACPlayerState* PS = DeadPlayerPS.Get())
	{
		UE_LOG(LogTemp, Display, TEXT("[Match] 玩家 %s 倒下"), *PS->GetPlayerName());
		HandlePlayerDeath(PS);
	}
}
