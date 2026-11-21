// make by linshao

#include "Network/CGameInstance.h"

#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/NetworkVersion.h"
#include "Misc/PackageName.h"
#include "Network/CGameState.h"
#include "Network/CNetCommands.h"
#include "Settings/CGameUserSettings.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "TimerManager.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

namespace
{
	constexpr float CJoinTimeoutSeconds = 10.0f;
	constexpr float CAudioVolumeFadeSeconds = 0.05f;

	/**
	 * 联机网络协议版本号：涉及 RPC 签名、复制属性布局或网络玩法协议等不兼容改动时递增。
	 * 与 Config/DefaultGame.ini 中的 ProjectVersion 以及引擎 NetCL 共同参与 FNetworkVersion CRC32 校验。
	 */
	constexpr uint32 CNetworkProtocolVersion = 1;

	void ConfigureNetworkVersion()
	{
		// 同步 DefaultGame.ini 的 ProjectVersion（打包与编辑器热改均保持单一事实源）
		FString ConfiguredProjectVersion;
		if (GConfig && GConfig->GetString(
			TEXT("/Script/EngineSettings.GeneralProjectSettings"),
			TEXT("ProjectVersion"),
			ConfiguredProjectVersion,
			GGameIni))
		{
			ConfiguredProjectVersion.TrimStartAndEndInline();
			if (!ConfiguredProjectVersion.IsEmpty() && FNetworkVersion::GetProjectVersion() != ConfiguredProjectVersion)
			{
				FNetworkVersion::SetProjectVersion(*ConfiguredProjectVersion);
			}
		}

		// 写入游戏网络协议版本（不覆写 GetLocalNetworkVersionOverride，保留引擎 NetCL 与 -networkversionoverride= 调试开关）
		if (FNetworkVersion::GetNetworkProtocolVersion(FGameNetworkCustomVersion::Guid) != CNetworkProtocolVersion)
		{
			FNetworkVersion::SetGameNetworkProtocolVersion(CNetworkProtocolVersion);
		}
		if (FNetworkVersion::GetCompatibleNetworkProtocolVersion(FGameNetworkCustomVersion::Guid) != CNetworkProtocolVersion)
		{
			FNetworkVersion::SetGameCompatibleNetworkProtocolVersion(CNetworkProtocolVersion);
		}

		const uint32 LocalChecksum = FNetworkVersion::GetLocalNetworkVersion();
		UE_LOG(LogTemp, Display, TEXT("[Net] 底层网络版本校验已就绪：ProjectVersion=%s | ProtocolVersion=%u | LocalChecksum=%u"),
			*FNetworkVersion::GetProjectVersion(), CNetworkProtocolVersion, LocalChecksum);
	}

	bool IsVersionMismatchFailure(const ENetworkFailure::Type FailureType)
	{
		switch (FailureType)
		{
		case ENetworkFailure::OutdatedClient:
		case ENetworkFailure::OutdatedServer:
		case ENetworkFailure::NetChecksumMismatch:
		case ENetworkFailure::NetGuidMismatch:
			return true;
		default:
			return false;
		}
	}

	FString FormatNetworkFailureReason(const ENetworkFailure::Type FailureType, const FString& ErrorString)
	{
		switch (FailureType)
		{
		case ENetworkFailure::OutdatedClient:
		case ENetworkFailure::OutdatedServer:
			return FString::Printf(
				TEXT("版本不兼容：当前版本（%s）与对方不一致，请确保服务端与客户端使用相同版本"),
				*FNetworkVersion::GetProjectVersion());

		case ENetworkFailure::NetChecksumMismatch:
		case ENetworkFailure::NetGuidMismatch:
			return FString::Printf(
				TEXT("网络协议校验不一致（当前版本 %s），请确保服务端与客户端版本一致"),
				*FNetworkVersion::GetProjectVersion());

		default:
			return !ErrorString.IsEmpty() ? ErrorString : FString(ENetworkFailure::ToString(FailureType));
		}
	}
}

void UCGameInstance::Init()
{
	Super::Init();

	ConfigureNetworkVersion();

	GEngine->OnNetworkFailure().AddUObject(this, &UCGameInstance::HandleEngineNetworkFailure);
	GEngine->OnTravelFailure().AddUObject(this, &UCGameInstance::HandleEngineTravelFailure);
	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UCGameInstance::HandlePostLoadMap);

	if (UCGameUserSettings* UserSettings = UCGameUserSettings::GetActionDemoSettings())
	{
		UserSettings->OnSettingsApplied.AddDynamic(this, &UCGameInstance::HandleSettingsApplied);
	}
}

void UCGameInstance::OnStart()
{
	Super::OnStart();

	UWorld* World = GetWorld();
	ApplyAudioVolumesForWorld(World);
	SyncBGMForWorld(World);
}

void UCGameInstance::Shutdown()
{
	if (UCGameUserSettings* UserSettings = UCGameUserSettings::GetActionDemoSettings())
	{
		UserSettings->OnSettingsApplied.RemoveDynamic(this, &UCGameInstance::HandleSettingsApplied);
	}

	if (IsValid(BGMComponent))
	{
		BGMComponent->Stop();
	}
	BGMComponent = nullptr;
	CurrentBGMSound = nullptr;
	SoundMixPushedWorld.Reset();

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

	// 旧世界销毁后音频组件随之释放，重置引用并在新世界重新推入混音器与 BGM
	BGMComponent = nullptr;
	CurrentBGMSound = nullptr;
	SoundMixPushedWorld.Reset();
	ApplyAudioVolumesForWorld(LoadedWorld);
	SyncBGMForWorld(LoadedWorld);

	// 加入成功的表现：加载完成的新世界是网络客户端世界（服务器下发的对局地图）
	if (bWaitingJoinResult && LoadedWorld && LoadedWorld->GetNetMode() == NM_Client)
	{
		FinishJoin(true, TEXT(""));
	}
}

void UCGameInstance::HandleEngineNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	const FString FormattedReason = FormatNetworkFailureReason(FailureType, ErrorString);
	if (IsVersionMismatchFailure(FailureType))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Net] 检测到网络版本/协议不兼容（%s）：ProjectVersion=%s | ProtocolVersion=%u | LocalChecksum=%u | 原始错误=%s"),
			ENetworkFailure::ToString(FailureType),
			*FNetworkVersion::GetProjectVersion(),
			CNetworkProtocolVersion,
			FNetworkVersion::GetLocalNetworkVersion(),
			*ErrorString);
	}

	// 等待加入结果期间，客户端侧的网络失败（PendingNetGame 的 NetDriver 为 NM_Client，部分失败 NetDriver 可能为空）都视为加入失败
	if (bWaitingJoinResult && (!NetDriver || NetDriver->GetNetMode() == NM_Client))
	{
		FinishJoin(false, FormattedReason);
		return;
	}

	// 对局中断线兜底：客户端世界在游玩阶段失去连接（房主返回标题解散/房主退出/连接超时/协议校验错位）→ 自动回主菜单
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

void UCGameInstance::HandleSettingsApplied()
{
	ApplyAudioVolumes();
}

void UCGameInstance::ApplyAudioVolumes()
{
	ApplyAudioVolumesForWorld(GetWorld());
}

void UCGameInstance::ApplyAudioVolumesForWorld(UWorld* TargetWorld)
{
	if (!TargetWorld || TargetWorld->GetNetMode() == NM_DedicatedServer || !MainSoundMix)
	{
		return;
	}

	const UCGameUserSettings* UserSettings = UCGameUserSettings::GetActionDemoSettings();
	const float MasterVol = UserSettings ? FMath::Clamp(UserSettings->MasterVolume, 0.0f, 1.0f) : 1.0f;
	const float BGMVol = UserSettings ? FMath::Clamp(UserSettings->BGMVolume, 0.0f, 1.0f) : 0.8f;
	const float SFXVol = UserSettings ? FMath::Clamp(UserSettings->SFXVolume, 0.0f, 1.0f) : 0.8f;

	if (SoundMixPushedWorld.Get() != TargetWorld)
	{
		UGameplayStatics::PushSoundMixModifier(TargetWorld, MainSoundMix);
		SoundMixPushedWorld = TargetWorld;
	}

	// SoundMix 在 AudioDevice::ApplySoundMixModifiers 中通过 bApplyToChildren 递归相乘：
	// Master(bApplyToChildren=true) * BGM(bApplyToChildren=true) = MasterVol * BGMVol
	if (MasterSoundClass)
	{
		UGameplayStatics::SetSoundMixClassOverride(
			TargetWorld, MainSoundMix, MasterSoundClass, MasterVol, 1.0f, CAudioVolumeFadeSeconds, true);
	}
	if (BGMSoundClass)
	{
		UGameplayStatics::SetSoundMixClassOverride(
			TargetWorld, MainSoundMix, BGMSoundClass, BGMVol, 1.0f, CAudioVolumeFadeSeconds, true);
	}
	if (SFXSoundClass)
	{
		UGameplayStatics::SetSoundMixClassOverride(
			TargetWorld, MainSoundMix, SFXSoundClass, SFXVol, 1.0f, CAudioVolumeFadeSeconds, true);
	}
}

void UCGameInstance::PlayBGM(USoundBase* NewBGM, float FadeTime)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	if (!NewBGM)
	{
		StopBGM(FadeTime);
		return;
	}

	// 正在播同一首 BGM 时直接保持，不重头播放
	if (CurrentBGMSound == NewBGM && IsValid(BGMComponent) && BGMComponent->IsPlaying())
	{
		return;
	}

	const float ResolvedFade = (FadeTime >= 0.0f) ? FadeTime : BGMFadeDuration;

	if (IsValid(BGMComponent))
	{
		if (ResolvedFade > 0.0f)
		{
			BGMComponent->FadeOut(ResolvedFade, 0.0f);
		}
		else
		{
			BGMComponent->Stop();
		}
		BGMComponent = nullptr;
	}

	CurrentBGMSound = NewBGM;

	UAudioComponent* NewComp = UGameplayStatics::CreateSound2D(
		World, NewBGM, 1.0f, 1.0f, 0.0f, nullptr, /*bPersistAcrossLevelTransition=*/false, /*bAutoDestroy=*/true);
	if (!NewComp)
	{
		CurrentBGMSound = nullptr;
		return;
	}

	// 标记为 UI 音轨，单机暂停菜单期间音乐不中断；并强制归入 SC_BGM 确保受 BGM 滑条控制
	NewComp->bIsUISound = true;
	if (BGMSoundClass)
	{
		NewComp->SoundClassOverride = BGMSoundClass;
	}

	if (ResolvedFade > 0.0f)
	{
		NewComp->FadeIn(ResolvedFade, 1.0f);
	}
	else
	{
		NewComp->Play();
	}

	BGMComponent = NewComp;
}

void UCGameInstance::StopBGM(float FadeTime)
{
	const float ResolvedFade = (FadeTime >= 0.0f) ? FadeTime : BGMFadeDuration;

	if (IsValid(BGMComponent))
	{
		if (ResolvedFade > 0.0f)
		{
			BGMComponent->FadeOut(ResolvedFade, 0.0f);
		}
		else
		{
			BGMComponent->Stop();
		}
	}

	BGMComponent = nullptr;
	CurrentBGMSound = nullptr;
}

void UCGameInstance::UpdateBGMForMatchPhase(EMatchPhase Phase)
{
	switch (Phase)
	{
	case EMatchPhase::BossIntro:
		// 入场 CG 期间淡出 BGM，把声音让给 LevelSequence 演出音轨
		StopBGM();
		break;

	case EMatchPhase::WaitingForPlayers:
	case EMatchPhase::Countdown:
		PlayBGM(ExplorationBGM);
		break;

	case EMatchPhase::InProgress:
		PlayBGM(CombatBGM);
		break;

	case EMatchPhase::CoopVictory:
	case EMatchPhase::SingleVictory:
	case EMatchPhase::PvpFinished:
		PlayBGM(VictoryBGM);
		break;

	case EMatchPhase::CoopDefeat:
		PlayBGM(DefeatBGM);
		break;

	default:
		break;
	}
}

bool UCGameInstance::IsMainMenuWorld(const UWorld* TargetWorld) const
{
	if (!TargetWorld || MainMenuMapPath.IsEmpty())
	{
		return false;
	}

	const FString CurrentMapName = UWorld::RemovePIEPrefix(TargetWorld->GetMapName());
	const FString ConfigShortName = FPackageName::GetShortName(MainMenuMapPath);
	return CurrentMapName.Equals(ConfigShortName, ESearchCase::IgnoreCase);
}

void UCGameInstance::SyncBGMForWorld(UWorld* TargetWorld)
{
	if (!TargetWorld || TargetWorld->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	if (IsMainMenuWorld(TargetWorld))
	{
		PlayBGM(MainMenuBGM);
	}
}
