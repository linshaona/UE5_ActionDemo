// make by linshao

#include "Network/CGameInstance.h"

#include "Engine/Engine.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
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
	// 新世界加载完成：上一轮断线兜底的"正在返回"标记复位（玩家已可开始下一轮加入）
	bReturningToMainMenu = false;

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
		return;
	}

	// 对局中断线兜底：客户端世界在游玩阶段失去连接（房主返回标题解散/房主退出/连接超时）→ 自动回主菜单
	if (World && World->GetNetMode() == NM_Client)
	{
		ReturnToMainMenuAfterDisconnect();
	}
}

void UCGameInstance::HandleEngineTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& FailureString)
{
	if (bWaitingJoinResult)
	{
		FinishJoin(false, FailureString);
		return;
	}

	// 对局中断线兜底：客户端跟随服务器旅行失败（如重新挑战时没跟上）→ 回主菜单
	if (World && World->GetNetMode() == NM_Client)
	{
		ReturnToMainMenuAfterDisconnect();
	}
}

void UCGameInstance::HandleJoinTimeout()
{
	if (bWaitingJoinResult)
	{
		FinishJoin(false, TEXT("Connection Timeout"));
	}
}

void UCGameInstance::ReturnToMainMenuAfterDisconnect()
{
	// 防重：旅行发起后旧世界销毁前可能收到多个失败事件，只处理一次
	if (bReturningToMainMenu)
	{
		return;
	}
	bReturningToMainMenu = true;

	UE_LOG(LogTemp, Warning, TEXT("[MultiMenu] 对局连接已断开，返回主菜单"));

	// 主菜单地图在蓝图子类的类默认值（MainMenuMapPath）中配置；未配置打警告并停留在当前地图
	if (MainMenuMapPath.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("[UCGameInstance] MainMenuMapPath 未配置（请在 BP_GameInstance 蓝图子类的类默认值中指定主菜单地图路径），跳过返回主菜单"));
		return;
	}

	if (APlayerController* PC = GetFirstLocalPlayerController())
	{
		// 客户端断开连接或单人模式统一使用 ClientTravel 加载主菜单地图
		PC->ClientTravel(MainMenuMapPath, TRAVEL_Absolute);
	}
	else if (UWorld* World = GetWorld())
	{
		UGameplayStatics::OpenLevel(World, FName(*MainMenuMapPath), true);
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
