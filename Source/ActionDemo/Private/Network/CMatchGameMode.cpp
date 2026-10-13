// make by linshao

#include "Network/CMatchGameMode.h"

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Player/CPlayerState.h"
#include "TimerManager.h"

ACMatchGameMode::ACMatchGameMode()
{
	PlayerStateClass = ACPlayerState::StaticClass();
}

void ACMatchGameMode::InitGameState()
{
	Super::InitGameState();

	if (ACGameState* MatchGS = GetMatchState())
	{
		MatchGS->SetMatchMode(GetMatchMode());
		MatchGS->OnAllRematchConfirmed.AddDynamic(this, &ACMatchGameMode::HandleAllRematchConfirmed);
	}
}

void ACMatchGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	ApplyConfiguredClasses();

	const FString AutoBeginOption = UGameplayStatics::ParseOption(Options, TEXT("AutoBegin"));
	ExpectedAutoBeginPlayers = AutoBeginOption == TEXT("") ? 0 : FCString::Atoi(*AutoBeginOption);
	if (ExpectedAutoBeginPlayers > 0)
	{
		UE_LOG(LogTemp, Display, TEXT("[Match] 重新挑战开局：等待 %d 人重连（%.0f 秒兜底）"),
			ExpectedAutoBeginPlayers, AutoBeginWaitTimeout);

		GetWorld()->GetTimerManager().SetTimer(
			AutoBeginTimeoutTimerHandle,
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				if (GetMatchState() && GetMatchState()->GetMatchPhase() == EMatchPhase::WaitingForPlayers)
				{
					UE_LOG(LogTemp, Warning, TEXT("[Match] 自动开局等待超时，按当前在线人数开局"));
					if (!UsesRegionFlow())
					{
						BeginMatch();
					}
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

	if (GetNumPlayers() >= GetMatchMaxPlayers())
	{
		ErrorMessage = FString::Printf(TEXT("服务器已满员（%d/%d）"), GetMatchMaxPlayers(), GetNumPlayers());
	}
}

void ACMatchGameMode::PostLogin(APlayerController* NewPlayer)
{
	AssignTeamId(NewPlayer);
	Super::PostLogin(NewPlayer);

	if (bAutoBeginWhenFull || (ExpectedAutoBeginPlayers > 0 && GetNumPlayers() >= ExpectedAutoBeginPlayers))
	{
		if (const ACGameState* MatchGS = GetMatchState();
			MatchGS && MatchGS->GetMatchPhase() == EMatchPhase::WaitingForPlayers)
		{
			if (GetNumPlayers() >= GetMatchMaxPlayers())
			{
				if (!UsesRegionFlow())
				{
					BeginMatch();
				}
			}
			else if (ExpectedAutoBeginPlayers > 0 && GetNumPlayers() >= ExpectedAutoBeginPlayers)
			{
				GetWorld()->GetTimerManager().ClearTimer(AutoBeginTimeoutTimerHandle);
				if (!UsesRegionFlow())
				{
					BeginMatch();
				}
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
			UE_LOG(LogTemp, Warning, TEXT("[Match] 地图中没有标签为 [%s] 的 PlayerStart，回落默认出生点"), *SpawnTag.ToString());
		}
	}

	return Super::FindPlayerStart_Implementation(Player, IncomingName);
}

float ACMatchGameMode::GetRespawnCountdown(const APlayerController* ForPC) const
{
	return 0.0f;
}

bool ACMatchGameMode::RequestPlayerRespawn(APlayerController* ForPC)
{
	UE_LOG(LogTemp, Warning, TEXT("[Match] 联机对局不支持本地复活请求（死亡结算由对局逻辑接管）"));
	return false;
}

void ACMatchGameMode::RestartMatch()
{
	if (!HasAuthority())
	{
		return;
	}

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get(); PC && PC->IsLocalController())
		{
			FInputModeGameOnly GameMode;
			PC->SetInputMode(GameMode);
			PC->bShowMouseCursor = false;
		}
	}

	const FString CurrentMapPath = UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName());
	const FString Options = FString::Printf(TEXT("%s?listen?game=%s?AutoBegin=%d"),
		*CurrentMapPath, *GetClass()->GetPathName(), GetNumPlayers());
	GetWorld()->ServerTravel(Options, false);
	UE_LOG(LogTemp, Display, TEXT("[Match] 重新挑战：%s"), *Options);
}

void ACMatchGameMode::HandleAllRematchConfirmed()
{
	if (HasAuthority())
	{
		UE_LOG(LogTemp, Display, TEXT("[Match] 全员确认重开，发起重新对局"));
		RestartMatch();
	}
}

void ACMatchGameMode::ApplyConfiguredClasses()
{
	if (MatchPawnClass)
	{
		DefaultPawnClass = MatchPawnClass;
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("[Match] %s 未配置 MatchPawnClass（Match|Classes），玩家无法正常出生"),
			*GetClass()->GetName());
	}

	if (MatchPlayerControllerClass)
	{
		PlayerControllerClass = MatchPlayerControllerClass;
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("[Match] %s 未配置 MatchPlayerControllerClass（Match|Classes），输入映射为空无法游玩"),
			*GetClass()->GetName());
	}
}

void ACMatchGameMode::AssignTeamId(APlayerController* PC)
{
	ACPlayerState* PS = PC ? PC->GetPlayerState<ACPlayerState>() : nullptr;
	if (!PS)
	{
		return;
	}

	PS->SetPlayerName(FString::Printf(TEXT("Player%d"), NextJoinNumber++));
	const int32 PlayerIndex = GameState ? GameState->PlayerArray.IndexOfByKey(PS) : 0;
	PS->SetTeamId(GetMatchMode() == EMatchMode::PvP ? (PlayerIndex % 2) : 0);
}
