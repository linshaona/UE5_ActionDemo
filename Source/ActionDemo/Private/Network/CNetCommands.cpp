// make by linshao

#include "Network/CNetCommands.h"

#include "AbilitySystem/CBaseAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "Character/CBaseEnemyCharacter.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTags/Tags.h"
#include "Games/CGameMode.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Network/ACCoopRegion.h"
#include "Network/CGameInstance.h"
#include "Network/CGameState.h"
#include "Network/CMatchGameMode.h"
#include "Player/CPlayerController.h"
#include "Player/CPlayerState.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"

namespace
{
	DEFINE_LOG_CATEGORY_STATIC(LogCNet, Log, All);

	/** 取当前世界的地图包路径（剥离 PIE 前缀），用于不需要指定地图的旅行（RestartMatch / StopHost / 已是服务器时的原地旅行） */
	FString GetCurrentMapPath(const UWorld* World)
	{
		if (!World)
		{
			return FString();
		}
		return UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
	}

	/** 调试击杀：血量置 0 + 显式派发死亡事件，完整复刻致死一击的效果 */
	void KillThroughHealthZero(UAbilitySystemComponent* ASC, const TCHAR* DebugName)
	{
		if (!ASC)
		{
			return;
		}
		if (ASC->HasMatchingGameplayTag(CTags::Status::Dead))
		{
			return; // 已死：不重复触发
		}
		// 血量置 0：OnHealthChanged 维护 bAlive 与死亡表现
		ASC->SetNumericAttributeBase(UCBaseAttributeSet::GetHealthAttribute(), 0.0f);

		// 关键：死亡派发在 AttributeSet::PostGameplayEffectExecute（仅伤害 GE 生效时走），
		// 直写属性会绕过它 → GA_Dead 不激活、Status.Dead 不打标 → 区域系统全瞎。
		// 这里显式派发与致死一击相同的死亡事件（GA_Dead 的触发源）
		FGameplayEventData Payload;
		Payload.EventTag = CTags::Event::Combat::Dead;
		Payload.Target = ASC->GetAvatarActor();
		Payload.EventMagnitude = 1.0f;
		ASC->HandleGameplayEvent(CTags::Event::Combat::Dead, &Payload);

		UE_LOG(LogCNet, Display, TEXT("[Net] 已击杀 %s（血量置 0 + 派发死亡事件）"), DebugName);
	}
}

namespace
{
	/** 取 BP_GameInstance 上配置的对局 GameMode 类（蓝图类默认值赋值，C++ 不持有类路径）；未配置时报错并返回空 */
	UClass* GetConfiguredMatchGameModeClass(const UWorld* World, const bool bCoop)
	{
		const UCGameInstance* GameInstance = World ? Cast<UCGameInstance>(World->GetGameInstance()) : nullptr;
		if (!GameInstance)
		{
			UE_LOG(LogCNet, Error, TEXT("[Net] Host 失败：找不到 UCGameInstance（确认 DefaultEngine.ini 的 GameInstanceClass 已注册 BP_GameInstance）"));
			return nullptr;
		}

		const TCHAR* ConfigPropertyName = bCoop ? TEXT("CoopMatchGameModeClass") : TEXT("PvPMatchGameModeClass");
		const TSubclassOf<AGameModeBase>& ConfiguredClass = bCoop ? GameInstance->CoopMatchGameModeClass : GameInstance->PvPMatchGameModeClass;
		if (!ConfiguredClass)
		{
			UE_LOG(LogCNet, Error, TEXT("[Net] Host 失败：BP_GameInstance 未配置 %s（Match 分类），请在编辑器类默认值中指定对局 GameMode（协作填 BP_CoopMatchGameMode，PvP 填 BP_PvPMatchGameMode）"),
				ConfigPropertyName);
			return nullptr;
		}
		return ConfiguredClass;
	}
}

void FCNetCommands::HostAsGameMode(const UClass* GameModeClass, const FString& MapPath, UWorld* World)
{
	if (!World || !GameModeClass)
	{
		return;
	}

	// 旅行地图：优先调用方显式指定的地图；缺省回落当前地图（已是服务器原地旅行时保持原地图）
	const FString TargetMap = !MapPath.IsEmpty() ? MapPath : GetCurrentMapPath(World);

	if (World->GetAuthGameMode())
	{
		// 已是服务器：以监听方式原地进行对局旅行
		const FString Options = FString::Printf(TEXT("%s?listen?game=%s"), *TargetMap, *GameModeClass->GetPathName());
		World->ServerTravel(Options, false);
	}
	else
	{
		// 单机/客户端：直接以 listen 选项打开地图，本机升格为监听服务器
		// OpenLevel 会自动在 Options 前补 "?"，这里不要再带（否则 URL 出现 "??" 与空 option）
		const FString Options = FString::Printf(TEXT("listen?game=%s"), *GameModeClass->GetPathName());
		UGameplayStatics::OpenLevel(World, FName(*TargetMap), true, Options);
	}

	UE_LOG(LogCNet, Display, TEXT("[Net] 已开局：地图 %s | GameMode %s"), *TargetMap, *GameModeClass->GetName());
}

void FCNetCommands::ApplyListenPort(int32 Port)
{
	const int32 ActualPort = Port > 0 ? Port : CDefaultNetPort;
	FURL::UrlConfig.DefaultPort = FMath::Clamp(ActualPort, 1, 65535);
	UE_LOG(LogCNet, Display, TEXT("[Net] 监听端口已设为 %d"), ActualPort);
}

namespace
{
	/** 解析 Host 命令参数：Args[0] 可选地图、Args[1] 可选端口；地图缺省按模式回落 BP_GameInstance 的 DefaultCoopMatchMap / DefaultPvPMatchMap，再缺省回落当前地图并打警告 */
	FString ResolveHostMapPath(const TArray<FString>& Args, UWorld* World, const bool bCoop, int32& OutPort)
	{
		FString MapPath;
		OutPort = CDefaultNetPort;
		if (Args.Num() >= 1 && !Args[0].IsEmpty())
		{
			MapPath = Args[0];
			if (Args.Num() >= 2)
			{
				OutPort = FCString::Atoi(*Args[1]);
			}
		}
		if (MapPath.IsEmpty() && World)
		{
			if (const UCGameInstance* GameInstance = Cast<UCGameInstance>(World->GetGameInstance()))
			{
				MapPath = bCoop ? GameInstance->DefaultCoopMatchMap : GameInstance->DefaultPvPMatchMap;
			}
		}
		if (MapPath.IsEmpty())
		{
			MapPath = GetCurrentMapPath(World);
			UE_LOG(LogCNet, Warning, TEXT("[Net] 未指定地图且 BP_GameInstance 未配置默认%s地图（Match 分类），回落当前地图 %s"),
				bCoop ? TEXT("协作") : TEXT("PvP"), *MapPath);
		}
		return MapPath;
	}
}

void FCNetCommands::HostCoop(const TArray<FString>& Args, UWorld* World)
{
	// 用法：ActionDemo.HostCoop [地图路径] [端口]；GameMode 类与缺省地图读 BP_GameInstance 类默认值，C++ 不持有任何路径
	UClass* GameModeClass = GetConfiguredMatchGameModeClass(World, true);
	if (!GameModeClass)
	{
		return;
	}

	int32 Port;
	const FString MapPath = ResolveHostMapPath(Args, World, true, Port);
	ApplyListenPort(Port);
	HostAsGameMode(GameModeClass, MapPath, World);
}

void FCNetCommands::HostPvP(const TArray<FString>& Args, UWorld* World)
{
	UClass* GameModeClass = GetConfiguredMatchGameModeClass(World, false);
	if (!GameModeClass)
	{
		return;
	}

	int32 Port;
	const FString MapPath = ResolveHostMapPath(Args, World, false, Port);
	ApplyListenPort(Port);
	HostAsGameMode(GameModeClass, MapPath, World);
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

	// 以当前对局的 GameMode 类与当前地图重新旅行（客户端自动跟随），不在 C++ 中硬编码地图路径
	const FString CurrentMapPath = GetCurrentMapPath(World);
	const FString GameModePath = GameMode->GetClass()->GetPathName();
	const FString Options = FString::Printf(TEXT("%s?listen?game=%s"), *CurrentMapPath, *GameModePath);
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

	// 旅行到不带 ?listen 的当前地图：关闭网络会话回到单机（连接中的客户端会被断开）
	World->ServerTravel(GetCurrentMapPath(World), false);
	UE_LOG(LogCNet, Display, TEXT("[Net] 已结束联机，回到单机"));
}

void FCNetCommands::KillBoss(const TArray<FString>& Args, UWorld* World)
{
	// 服务器命令：秒杀当前区域 Boss——区域通关/推进/检查点复活的提前测试，不依赖真实 Boss 数值。
	// 不带参秒杀整个编队；带 1 起始序号（如 ActionDemo.KillBoss 1）只杀对应那一只，测减员狂暴等单只死亡联动
	const ACGameState* MatchGS = World ? World->GetGameState<ACGameState>() : nullptr;
	if (!MatchGS || MatchGS->GetBossEnemies().Num() == 0)
	{
		UE_LOG(LogCNet, Warning, TEXT("[Net] KillBoss 失败：当前没有 Boss（不在 coop 对局，或战斗尚未开始）"));
		return;
	}

	const TArray<TObjectPtr<ACBaseEnemyCharacter>>& Bosses = MatchGS->GetBossEnemies();
	int32 OnlyIndex = INDEX_NONE;
	if (Args.Num() > 0)
	{
		OnlyIndex = FCString::Atoi(*Args[0]) - 1;
		if (OnlyIndex < 0 || OnlyIndex >= Bosses.Num())
		{
			UE_LOG(LogCNet, Warning, TEXT("[Net] KillBoss 失败：序号 %s 越界（当前编队 %d 只，按生成顺序 1 起始）"),
				*Args[0], Bosses.Num());
			return;
		}
	}

	for (int32 i = 0; i < Bosses.Num(); ++i)
	{
		if (OnlyIndex != INDEX_NONE && i != OnlyIndex)
		{
			continue;
		}

		ACBaseEnemyCharacter* Boss = Bosses[i].Get();
		UAbilitySystemComponent* ASC = Boss ? Boss->GetAbilitySystemComponent() : nullptr;
		if (ASC && !ASC->HasMatchingGameplayTag(CTags::Status::Dead))
		{
			KillThroughHealthZero(ASC, *Boss->GetName());
		}
	}
}

void FCNetCommands::KillAllPlayers(const TArray<FString>& Args, UWorld* World)
{
	// 服务器命令：全队倒下——区域失败提示/检查点重置的提前测试（单人时即击杀自己）
	if (!World || !World->GetAuthGameMode())
	{
		UE_LOG(LogCNet, Warning, TEXT("[Net] KillPlayers 失败：仅服务器（房主窗口）可用"));
		return;
	}

	int32 Killed = 0;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const ACPlayerState* PS = PC ? Cast<ACPlayerState>(PC->PlayerState) : nullptr;
		UAbilitySystemComponent* ASC = PS ? PS->GetAbilitySystemComponent() : nullptr;
		if (!ASC)
		{
			continue;
		}
		KillThroughHealthZero(ASC, *GetNameSafe(PC));
		++Killed;
	}
	if (Killed == 0)
	{
		UE_LOG(LogCNet, Warning, TEXT("[Net] KillPlayers：没有可击杀的玩家"));
	}
}

void FCNetCommands::GotoRegion(const TArray<FString>& Args, UWorld* World)
{
	// 服务器命令：把所有玩家的 pawn 传送到指定区域圈心——区域内容流送（进圈加载/旧区卸载）的测试手段，免去手动跑图
	if (!World || !World->GetAuthGameMode())
	{
		UE_LOG(LogCNet, Warning, TEXT("[Net] GotoRegion 失败：仅服务器（房主窗口）可用"));
		return;
	}

	const int32 RegionIndex = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 0;
	ACCoopRegion* Target = nullptr;
	for (TActorIterator<ACCoopRegion> It(World); It; ++It)
	{
		if (It->GetRegionIndex() == RegionIndex)
		{
			Target = *It;
			break;
		}
	}
	if (!Target)
	{
		UE_LOG(LogCNet, Warning, TEXT("[Net] GotoRegion 失败：地图中没有序号为 %d 的 ACCoopRegion"), RegionIndex);
		return;
	}

	int32 Teleported = 0;
	const FVector Center = Target->GetArenaCenter();
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr;
		if (!Pawn)
		{
			continue;
		}
		// 抬高 150cm 无扫描直传（胶囊落地由重力接管），避免与地面/演出残骸卡碰撞
		Pawn->SetActorLocation(Center + FVector(0.0f, 0.0f, 150.0f), false);
		++Teleported;
	}
	UE_LOG(LogCNet, Display, TEXT("[Net] 已把 %d 个玩家传送到区域 %d 圈心 %s"), Teleported, RegionIndex, *Center.ToString());
}

void FCNetCommands::BossDistantATK(const TArray<FString>& Args, UWorld* World)
{
	// 服务器命令：触发 Boss 突进拉近技——验证 Root Motion Source 位移/距离门禁，不依赖行为树
	const ACGameState* MatchGS = World ? World->GetGameState<ACGameState>() : nullptr;
	ACBaseEnemyCharacter* Boss = MatchGS ? MatchGS->GetBossEnemy() : nullptr;
	if (!Boss)
	{
		UE_LOG(LogCNet, Warning, TEXT("[Net] BossDistantATK 失败：当前没有 Boss（不在 coop 对局，或战斗尚未开始）"));
		return;
	}

	UAbilitySystemComponent* BossASC = Boss->GetAbilitySystemComponent();
	if (!BossASC)
	{
		return;
	}

	// 缺省 P1；参数带 "2" 切第二段
	const FGameplayTag DashTag = (Args.Num() > 0 && Args[0].Contains(TEXT("2")))
		? CTags::Abilities::Enemy::Area1::Boss::Melee::DistantP2
		: CTags::Abilities::Enemy::Area1::Boss::Melee::DistantP1;

	FGameplayTagContainer DashTags(DashTag);
	if (BossASC->TryActivateAbilitiesByTag(DashTags))
	{
		UE_LOG(LogCNet, Display, TEXT("[Net] BossDistantATK：已触发 %s"), *DashTag.ToString());
	}
	else
	{
		// 距离门禁/互踩锁未过都会走到这里：贴太近试 P1 被拒属预期行为
		UE_LOG(LogCNet, Warning, TEXT("[Net] BossDistantATK：%s 激活被拒（距离门禁或攻击中互踩锁）"), *DashTag.ToString());
	}
}

void FCNetCommands::BorisRemoteATK(const TArray<FString>& Args, UWorld* World)
{
	// 服务器命令：触发 Boris 远程压制技——验证胶囊推进波判定区（推进/扩张/穿透结算），不依赖行为树
	const ACGameState* MatchGS = World ? World->GetGameState<ACGameState>() : nullptr;
	ACBaseEnemyCharacter* Boss = MatchGS ? MatchGS->GetBossEnemy() : nullptr;
	if (!Boss)
	{
		UE_LOG(LogCNet, Warning, TEXT("[Net] BorisRemoteATK 失败：当前没有 Boss（不在 coop 对局，或战斗尚未开始）"));
		return;
	}

	UAbilitySystemComponent* BossASC = Boss->GetAbilitySystemComponent();
	if (!BossASC)
	{
		return;
	}

	const FGameplayTag RemoteTag = CTags::Abilities::Enemy::Area1::Boss::Ranged::RemoteATK;
	FGameplayTagContainer RemoteTags(RemoteTag);
	if (BossASC->TryActivateAbilitiesByTag(RemoteTags))
	{
		UE_LOG(LogCNet, Display, TEXT("[Net] BorisRemoteATK：已触发 %s"), *RemoteTag.ToString());
	}
	else
	{
		UE_LOG(LogCNet, Warning, TEXT("[Net] BorisRemoteATK：%s 激活被拒（攻击中互踩锁，等上一招结束）"), *RemoteTag.ToString());
	}
}

void FCNetCommands::SkipIntro(const TArray<FString>& Args, UWorld* World)
{
	// 任一端输入即生效：服务器/单机拓扑直接结算（GM 仅在 BossIntro 阶段放行，幂等）；
	// 客户端经 PlayerController RPC 上报服务器——全员任一人跳过即全端结束演出
	if (!World)
	{
		return;
	}

	if (ACGameMode* GM = World->GetAuthGameMode<ACGameMode>())
	{
		GM->SkipBossIntro();
		return;
	}

	if (ACPlayerController* PC = Cast<ACPlayerController>(World->GetFirstPlayerController()))
	{
		PC->ServerSkipBossIntro();
		UE_LOG(LogCNet, Display, TEXT("[Net] 客户端已请求跳过 Boss 入场 CG"));
	}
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

	FAutoConsoleCommandWithWorldAndArgs GCmdKillBoss(
		TEXT("ActionDemo.KillBoss"),
		TEXT("调试：秒杀当前区域 Boss（区域通关/推进/检查点复活的提前测试）"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FCNetCommands::KillBoss));

	FAutoConsoleCommandWithWorldAndArgs GCmdBossDistantATK(
		TEXT("ActionDemo.BossDistantATK"),
		TEXT("调试：触发 Boss 突进拉近技（验证 Root Motion Source 位移/距离门禁）：ActionDemo.BossDistantATK [P1|P2]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FCNetCommands::BossDistantATK));

	FAutoConsoleCommandWithWorldAndArgs GCmdBorisRemoteATK(
		TEXT("ActionDemo.BorisRemoteATK"),
		TEXT("调试：触发 Boris 远程压制技（验证胶囊推进波判定区：随时间前向推进+可选半径扩张）：ActionDemo.BorisRemoteATK"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FCNetCommands::BorisRemoteATK));

	FAutoConsoleCommandWithWorldAndArgs GCmdKillAllPlayers(
		TEXT("ActionDemo.KillPlayers"),
		TEXT("调试：全队倒下（区域失败提示/检查点重置的提前测试）"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FCNetCommands::KillAllPlayers));

	FAutoConsoleCommandWithWorldAndArgs GCmdGotoRegion(
		TEXT("ActionDemo.GotoRegion"),
		TEXT("调试：把所有玩家传送到指定区域圈心（测区域内容流送）：ActionDemo.GotoRegion <区域序号>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FCNetCommands::GotoRegion));

	FAutoConsoleCommandWithWorldAndArgs GCmdSkipIntro(
		TEXT("ActionDemo.SkipIntro"),
		TEXT("调试：跳过 Boss 入场 CG（服务器/单机直接结算；客户端经 RPC 上报，任一玩家跳过即全端结束并进入开战倒计时）"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FCNetCommands::SkipIntro));
}
