// make by linshao

#include "Network/CGameInstance.h"

#include "Engine/Engine.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Network/CNetCommands.h"
#include "TimerManager.h"
#include "UObject/UObjectGlobals.h"

namespace
{
	constexpr float CJoinTimeoutSeconds = 10.0f;
}

void UCGameInstance::Init()
{
	Super::Init();

	GEngine->OnNetworkFailure().AddUObject(this, &UCGameInstance::HandleEngineNetworkFailure);
	GEngine->OnTravelFailure().AddUObject(this, &UCGameInstance::HandleEngineTravelFailure);
	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UCGameInstance::HandlePostLoadMap);
}

void UCGameInstance::Shutdown()
{
	if (GEngine)
	{
		GEngine->OnNetworkFailure().RemoveAll(this);
		GEngine->OnTravelFailure().RemoveAll(this);
	}
	FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);

	Super::Shutdown();
}

bool UCGameInstance::JoinMatch(const FString& ServerAddress)
{
	APlayerController* PC = GetFirstLocalPlayerController();
	UE_LOG(LogTemp, Display, TEXT("[MultiMenu] GameInstance::JoinMatch 收到地址: '%s'，本地 PC: %s"),
		*ServerAddress, *GetNameSafe(PC));
	if (!PC)
	{
		return false;
	}

	FString TargetAddress = ServerAddress.TrimStartAndEnd();
	if (TargetAddress.IsEmpty())
	{
		TargetAddress = TEXT("127.0.0.1");
	}
	if (!TargetAddress.Contains(TEXT(":")))
	{
		TargetAddress = FString::Printf(TEXT("%s:%d"), *TargetAddress, CDefaultNetPort);
	}

	bWaitingJoinResult = true;
	PC->ClientTravel(TargetAddress, TRAVEL_Absolute);

	// 连接阶段旧世界（菜单地图）仍在 Tick，用它的定时器做超时兜底；成功进图时旧世界销毁，超时自然失效
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(JoinTimeoutHandle, this, &UCGameInstance::HandleJoinTimeout, CJoinTimeoutSeconds, false);
	}

	return true;
}

void UCGameInstance::HandlePostLoadMap(UWorld* LoadedWorld)
{
	// 加入成功的表现：加载完成的新世界是网络客户端世界（服务器下发的对局地图）
	if (bWaitingJoinResult && LoadedWorld && LoadedWorld->GetNetMode() == NM_Client)
	{
		FinishJoin(true, TEXT(""));
	}
}

void UCGameInstance::HandleEngineNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	// 等待加入结果期间，客户端侧的网络失败（PendingNetGame 的 NetDriver 为 NM_Client，部分失败 NetDriver 可能为空）都视为加入失败
	if (bWaitingJoinResult && (!NetDriver || NetDriver->GetNetMode() == NM_Client))
	{
		FinishJoin(false, ErrorString);
	}
}

void UCGameInstance::HandleEngineTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& FailureString)
{
	if (bWaitingJoinResult)
	{
		FinishJoin(false, FailureString);
	}
}

void UCGameInstance::HandleJoinTimeout()
{
	if (bWaitingJoinResult)
	{
		FinishJoin(false, TEXT("Connection Timeout"));
	}
}

void UCGameInstance::FinishJoin(bool bSucceeded, const FString& Reason)
{
	bWaitingJoinResult = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(JoinTimeoutHandle);
	}
	OnJoinRoomResult.Broadcast(bSucceeded, Reason);
}
