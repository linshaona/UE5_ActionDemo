// make by linshao

#include "Network/CMatchGameMode.h"

#include "AbilitySystemComponent.h"
#include "Character/CPlayerCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "GameplayTags/Tags.h"
#include "Kismet/GameplayStatics.h"
#include "Player/CPlayerController.h"
#include "Player/CSpectatorPawn.h"
#include "Player/CPlayerState.h"
#include "TimerManager.h"

ACMatchGameMode::ACMatchGameMode()
{
	// 对局统一使用 C++ 框架类；Pawn / PlayerController 的 BP 资产（网格体、动画与输入映射配置）
	// 不在 C++ 中用路径引用，改由蓝图子类的类默认值配置（MatchPawnClass / MatchPlayerControllerClass），见 ApplyConfiguredClasses
	GameStateClass = ACGameState::StaticClass();
	PlayerStateClass = ACPlayerState::StaticClass();

	// 旁观者 Pawn：EI 适配的自由飞行相机（多人不复活，倒下即入旁观）
	SpectatorClass = ACSpectatorPawn::StaticClass();
}

void ACMatchGameMode::InitGameState()
{
	Super::InitGameState();

	if (ACGameState* MatchGS = Cast<ACGameState>(GameState))
	{
		MatchGS->SetMatchMode(GetMatchMode());
	}
}

void ACMatchGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	// 应用蓝图子类配置的 Pawn / PlayerController 类（替代旧版 ConstructorHelpers 硬编码路径）
	ApplyConfiguredClasses();

	// 重新挑战旅行带 ?AutoBegin=N：期望 N 人全部重连后自动倒计时开局
	const FString AutoBeginOption = UGameplayStatics::ParseOption(Options, TEXT("AutoBegin"));
	ExpectedAutoBeginPlayers = AutoBeginOption == TEXT("") ? 0 : FCString::Atoi(*AutoBeginOption);
	if (ExpectedAutoBeginPlayers > 0)
	{
		UE_LOG(LogTemp, Display, TEXT("[Match] 重新挑战开局：等待 %d 人重连（%.0f 秒兜底）"),
			ExpectedAutoBeginPlayers, AutoBeginWaitTimeout);

		// 兜底：有人没连回来时到点照样开局，避免卡死在等待阶段
		GetWorld()->GetTimerManager().SetTimer(
			AutoBeginTimeoutTimerHandle,
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				if (GetMatchState() && GetMatchState()->GetMatchPhase() == EMatchPhase::WaitingForPlayers)
				{
					UE_LOG(LogTemp, Warning, TEXT("[Match] 自动开局等待超时，按当前在线人数开局"));
					BeginMatch();
				}
			}),
			AutoBeginWaitTimeout,
			false);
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

	// 4. 满员自动开局（PvP）或重新挑战全员重连后自动开局
	if (bAutoBeginWhenFull
		|| (ExpectedAutoBeginPlayers > 0 && GetNumPlayers() >= ExpectedAutoBeginPlayers))
	{
		if (const ACGameState* MatchGS = GetMatchState();
			MatchGS && MatchGS->GetMatchPhase() == EMatchPhase::WaitingForPlayers)
		{
			if (GetNumPlayers() >= GetMatchMaxPlayers())
			{
				BeginMatch();
			}
			else if (ExpectedAutoBeginPlayers > 0 && GetNumPlayers() >= ExpectedAutoBeginPlayers)
			{
				// 重连人数到齐（允许比满员少，中途退出的人不再等待）
				GetWorld()->GetTimerManager().ClearTimer(AutoBeginTimeoutTimerHandle);
				BeginMatch();
			}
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

	MatchGS->SetWinnerPlayerState(Winner);
	MatchGS->SetMatchPhase(ResultPhase);
	UE_LOG(LogTemp, Display, TEXT("[Match] 对局结束：%d"), static_cast<int32>(ResultPhase));
}

void ACMatchGameMode::RestartMatch()
{
	if (!HasAuthority())
	{
		return;
	}

	// 与 FCNetCommands::RestartMatch 同一旅行方式，追加 ?AutoBegin=N 让全员重连后自动倒计时开局
	// 地图取当前世界的包名（剥离 PIE 前缀），不再在 C++ 中硬编码地图路径
	const FString CurrentMapPath = UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName());
	const FString Options = FString::Printf(TEXT("%s?listen?game=%s?AutoBegin=%d"),
		*CurrentMapPath, *GetClass()->GetPathName(), GetNumPlayers());
	GetWorld()->ServerTravel(Options, false);
	UE_LOG(LogTemp, Display, TEXT("[Match] 重新挑战：%s"), *Options);
}

void ACMatchGameMode::ApplyConfiguredClasses()
{
	// Pawn 类：优先蓝图子类配置；未配置回落 C++ 原生类并打警告（原生类无外观与输入配置，仅供流程跑通）
	if (MatchPawnClass)
	{
		DefaultPawnClass = MatchPawnClass;
	}
	else
	{
		DefaultPawnClass = ACPlayerCharacter::StaticClass();
		UE_LOG(LogTemp, Warning, TEXT("[ACMatchGameMode] %s 未配置 MatchPawnClass（Match|Classes），回落 C++ ACPlayerCharacter（无外观与输入配置，将无法正常游玩）；请在蓝图子类的类默认值中指定"),
			*GetClass()->GetName());
	}

	// PlayerController 类：同上
	if (MatchPlayerControllerClass)
	{
		PlayerControllerClass = MatchPlayerControllerClass;
	}
	else
	{
		PlayerControllerClass = ACPlayerController::StaticClass();
		UE_LOG(LogTemp, Warning, TEXT("[ACMatchGameMode] %s 未配置 MatchPlayerControllerClass（Match|Classes），回落 C++ ACPlayerController（输入映射为空，将无法正常游玩）；请在蓝图子类的类默认值中指定"),
			*GetClass()->GetName());
	}
}

// -------------------------------------------------------------------
// 死亡与旁观
// -------------------------------------------------------------------
// 多人模式不复活：玩家倒下即转入旁观，保持到对局结束（由子类 HandlePlayerDeath 决定后续流程）

void ACMatchGameMode::MakePlayerSpectate(ACPlayerState* DeadPlayer)
{
	APlayerController* PC = Cast<APlayerController>(DeadPlayer ? DeadPlayer->GetOwner() : nullptr);
	if (!HasAuthority() || !PC || PC->IsInState(NAME_Spectating))
	{
		return;
	}

	// StartSpectatingOnly：unpossess 尸体布娃娃 → 引擎在当前镜头位置生成旁观 Pawn 并 possess → 全端同步 Spectating 状态
	PC->StartSpectatingOnly();
	UE_LOG(LogTemp, Display, TEXT("[Match] 玩家 %s 进入旁观"), *GetNameSafe(PC));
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
