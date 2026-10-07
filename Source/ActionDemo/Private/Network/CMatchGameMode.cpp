// make by linshao

#include "Network/CMatchGameMode.h"

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "GameplayTags/Tags.h"
#include "Kismet/GameplayStatics.h"
#include "Player/CPlayerState.h"
#include "TimerManager.h"

ACMatchGameMode::ACMatchGameMode()
{
	// 框架类沿用 C++ 架构类（BP 子类可在编辑器覆盖）；Pawn / PlayerController / 旁观 Pawn 等
	// 内容资产相关的类一律不在 C++ 中指定：Pawn/PC 由蓝图子类的类默认值配置（MatchPawnClass /
	// MatchPlayerControllerClass，见 ApplyConfiguredClasses），SpectatorClass 在蓝图子类中直接指定
	GameStateClass = ACGameState::StaticClass();
	PlayerStateClass = ACPlayerState::StaticClass();
}

void ACMatchGameMode::InitGameState()
{
	Super::InitGameState();

	if (ACGameState* MatchGS = Cast<ACGameState>(GameState))
	{
		MatchGS->SetMatchMode(GetMatchMode());

		// 双方确认重开：GameState 全员确认广播 → 发起 ServerTravel 重开（客户端自动跟随）
		MatchGS->OnAllRematchConfirmed.AddDynamic(this, &ACMatchGameMode::HandleAllRematchConfirmed);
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

float ACMatchGameMode::GetRespawnCountdown(const APlayerController* ForPC) const
{
	// 联机对局无本地复活倒计时（死亡 UI 按对局流程展示，死亡结算由对局逻辑接管）
	return 0.0f;
}

bool ACMatchGameMode::RequestPlayerRespawn(APlayerController* ForPC)
{
	// 拒绝本地自复活：coop 走区域重置后的检查点复活（ReviveDeadPlayersAt），PvP 走延迟判定
	UE_LOG(LogTemp, Warning, TEXT("[Match] 联机对局不支持本地复活请求（死亡结算由对局逻辑接管）"));
	return false;
}

void ACMatchGameMode::RestartMatch()
{
	if (!HasAuthority())
	{
		return;
	}

	// 旅行前恢复本机游戏输入：结算页接管了纯 UI 模式，其忽略输入位挂在 GameViewportClient 上
	// 跨 ServerTravel 存活，新关卡的 PlayerController 不会再调用 SetInputMode——不复位则重开后
	// 房主输入冻结（客户端侧由结算控件 NativeDestruct 的兜底恢复收口）
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get(); PC && PC->IsLocalController())
		{
			FInputModeGameOnly GameMode;
			PC->SetInputMode(GameMode);
			PC->bShowMouseCursor = false;
		}
	}

	// 与 FCNetCommands::RestartMatch 同一旅行方式，追加 ?AutoBegin=N 让全员重连后自动倒计时开局
	// 地图取当前世界的包名（剥离 PIE 前缀），不再在 C++ 中硬编码地图路径
	const FString CurrentMapPath = UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName());
	const FString Options = FString::Printf(TEXT("%s?listen?game=%s?AutoBegin=%d"),
		*CurrentMapPath, *GetClass()->GetPathName(), GetNumPlayers());
	GetWorld()->ServerTravel(Options, false);
	UE_LOG(LogTemp, Display, TEXT("[Match] 重新挑战：%s"), *Options);
}

void ACMatchGameMode::HandleAllRematchConfirmed()
{
	// 双方/全员都确认重开：以当前模式 ServerTravel 重开对局，客户端自动跟随并自动倒计时开局
	if (HasAuthority())
	{
		UE_LOG(LogTemp, Display, TEXT("[Match] 全员确认重开，发起重新对局"));
		RestartMatch();
	}
}

void ACMatchGameMode::ApplyConfiguredClasses()
{
	// 只认蓝图子类的类默认值配置，不再回落 C++ 裸类（裸类无外观与输入配置，跑了也玩不了）；
	// 缺配置直接报错，让配置问题在开局瞬间就暴露
	if (MatchPawnClass)
	{
		DefaultPawnClass = MatchPawnClass;
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("[ACMatchGameMode] %s 未配置 MatchPawnClass（Match|Classes），玩家无法正常出生；请在蓝图子类的类默认值中指定（如 BP_PlayerCharacter）"),
			*GetClass()->GetName());
	}

	if (MatchPlayerControllerClass)
	{
		PlayerControllerClass = MatchPlayerControllerClass;
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("[ACMatchGameMode] %s 未配置 MatchPlayerControllerClass（Match|Classes），输入映射为空无法游玩；请在蓝图子类的类默认值中指定（如 BP_PlayerController）"),
			*GetClass()->GetName());
	}
}

// -------------------------------------------------------------------
// 死亡与旁观
// -------------------------------------------------------------------
// 多人模式不复活：倒下后是否转入旁观由玩家在死亡 UI 点 [进入旁观] 触发
// （ACPlayerController::ServerEnterSpectate，服务器校验 Status.Dead 后 StartSpectatingOnly），
// GameMode 不再自动旁观；全灭/判负判定只看 Status.Dead 标签，与是否已旁观无关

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

	// 按加入顺序命名：房主 Player1，后加入依次 2/3/4（PlayerName 原生复制全端可读，队友面板/头顶名牌直接展示）。
	// 用递增计数器而非 PlayerArray 下标：玩家中途退出后新加入者不会顶用旧编号导致重名
	PS->SetPlayerName(FString::Printf(TEXT("Player%d"), NextJoinNumber++));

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
