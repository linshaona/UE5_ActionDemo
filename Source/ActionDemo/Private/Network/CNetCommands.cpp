// make by linshao

#include "Network/CNetCommands.h"

#include "Engine/EngineBaseTypes.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Network/CMatchGameMode.h"

namespace
{
	// 复用默认地图（联机模式经由 ?game= 指定 GameMode 类，不改单机默认 BP_Gamemode）
	const FString CLevelPath = TEXT("/Game/ActionDemo/Maps/Level0");

	DEFINE_LOG_CATEGORY_STATIC(LogCNet, Log, All);
}

void FCNetCommands::HostAsGameMode(const FString& GameModeClassPath, UWorld* World)
{
	if (!World)
	{
		return;
	}

	if (World->GetAuthGameMode())
	{
		// 已是服务器：以监听方式原地进行对局旅行
		const FString Options = FString::Printf(TEXT("%s?listen?game=%s"), *CLevelPath, *GameModeClassPath);
		World->ServerTravel(Options, false);
	}
	else
	{
		// 单机/客户端：直接以 listen 选项打开地图，本机升格为监听服务器
		const FString Options = FString::Printf(TEXT("?listen?game=%s"), *GameModeClassPath);
		UGameplayStatics::OpenLevel(World, FName(*CLevelPath), true, Options);
	}

	UE_LOG(LogCNet, Display, TEXT("[Net] 已开局：模式 GameMode = %s"), *GameModeClassPath);
}

void FCNetCommands::ApplyListenPort(int32 Port)
{
	const int32 ActualPort = Port > 0 ? Port : CDefaultNetPort;
	FURL::UrlConfig.DefaultPort = FMath::Clamp(ActualPort, 1, 65535);
	UE_LOG(LogCNet, Display, TEXT("[Net] 监听端口已设为 %d"), ActualPort);
}

void FCNetCommands::HostCoop(const TArray<FString>& Args, UWorld* World)
{
	// 可选参数：ActionDemo.HostCoop [端口]，缺省回落默认端口 7777
	ApplyListenPort(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : CDefaultNetPort);
	HostAsGameMode(TEXT("/Script/ActionDemo.ACCoopMatchGameMode"), World);
}

void FCNetCommands::HostPvP(const TArray<FString>& Args, UWorld* World)
{
	ApplyListenPort(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : CDefaultNetPort);
	HostAsGameMode(TEXT("/Script/ActionDemo.ACPvPMatchGameMode"), World);
}

void FCNetCommands::JoinHost(const TArray<FString>& Args, UWorld* World)
{
	if (!World)
	{
		return;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	if (!PC)
	{
		UE_LOG(LogCNet, Warning, TEXT("[Net] Join 失败：找不到本地 PlayerController"));
		return;
	}

	// 未带参默认本机（方便同机双开测试）；支持 "ip:port" 一体或 "ip port" 两参数
	// （此前只读 Args[0]，"ip port" 的端口被静默丢弃、总连默认端口）
	FString Address = Args.Num() > 0 ? Args[0] : TEXT("127.0.0.1");
	if (!Address.Contains(TEXT(":")))
	{
		if (Args.Num() > 1 && !Args[1].IsEmpty())
		{
			Address = FString::Printf(TEXT("%s:%s"), *Address, *Args[1]);
		}
		else
		{
			Address = FString::Printf(TEXT("%s:%d"), *Address, CDefaultNetPort);
		}
	}

	UE_LOG(LogCNet, Display, TEXT("[Net] 正在连接 %s ..."), *Address);
	PC->ClientTravel(Address, TRAVEL_Absolute);
}

void FCNetCommands::BeginMatch(const TArray<FString>& Args, UWorld* World)
{
	ACMatchGameMode* MatchMode = World ? Cast<ACMatchGameMode>(World->GetAuthGameMode()) : nullptr;
	if (!MatchMode)
	{
		UE_LOG(LogCNet, Warning, TEXT("[Net] BeginMatch 失败：当前不在联机对局中（仅房主可用）"));
		return;
	}

	MatchMode->BeginMatch();
}

void FCNetCommands::RestartMatch(const TArray<FString>& Args, UWorld* World)
{
	AGameModeBase* GameMode = World ? World->GetAuthGameMode() : nullptr;
	if (!GameMode)
	{
		UE_LOG(LogCNet, Warning, TEXT("[Net] RestartMatch 失败：当前不是服务器"));
		return;
	}

	// 以当前对局的 GameMode 类重新旅行（客户端自动跟随）
	const FString GameModePath = GameMode->GetClass()->GetPathName();
	const FString Options = FString::Printf(TEXT("%s?listen?game=%s"), *CLevelPath, *GameModePath);
	World->ServerTravel(Options, false);
	UE_LOG(LogCNet, Display, TEXT("[Net] 重开对局：%s"), *GameModePath);
}

void FCNetCommands::StopHost(const TArray<FString>& Args, UWorld* World)
{
	if (!World || !World->GetAuthGameMode())
	{
		UE_LOG(LogCNet, Warning, TEXT("[Net] StopHost 失败：当前不是服务器"));
		return;
	}

	// 旅行到不带 ?listen 的地图：关闭网络会话回到单机（连接中的客户端会被断开）
	World->ServerTravel(CLevelPath, false);
	UE_LOG(LogCNet, Display, TEXT("[Net] 已结束联机，回到单机"));
}

namespace
{
	FAutoConsoleCommandWithWorldAndArgs GCmdHostCoop(
		TEXT("ActionDemo.HostCoop"),
		TEXT("以监听服务器开局协作讨伐 Boss 模式（最多 4 人；可选端口：ActionDemo.HostCoop [端口]）"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FCNetCommands::HostCoop));

	FAutoConsoleCommandWithWorldAndArgs GCmdHostPvP(
		TEXT("ActionDemo.HostPvP"),
		TEXT("以监听服务器开局 PvP 1v1 模式（满 2 人自动进入倒计时；可选端口：ActionDemo.HostPvP [端口]）"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FCNetCommands::HostPvP));

	FAutoConsoleCommandWithWorldAndArgs GCmdJoin(
		TEXT("ActionDemo.Join"),
		TEXT("加入局域网房主：ActionDemo.Join <IP>[:端口] 或 ActionDemo.Join <IP> <端口>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FCNetCommands::JoinHost));

	FAutoConsoleCommandWithWorldAndArgs GCmdBeginMatch(
		TEXT("ActionDemo.BeginMatch"),
		TEXT("房主手动开局（进入倒计时并生成 Boss）"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FCNetCommands::BeginMatch));

	FAutoConsoleCommandWithWorldAndArgs GCmdRestartMatch(
		TEXT("ActionDemo.RestartMatch"),
		TEXT("房主以原模式重开本局"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FCNetCommands::RestartMatch));

	FAutoConsoleCommandWithWorldAndArgs GCmdStopHost(
		TEXT("ActionDemo.StopHost"),
		TEXT("房主结束联机回到单机"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FCNetCommands::StopHost));
}
