// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Engine/TimerHandle.h"
#include "CGameInstance.generated.h"

class AGameModeBase;
class UAudioComponent;
class USoundBase;
class USoundClass;
class USoundMix;
enum class EMatchPhase : uint8;

/** 加入房间结果：bSucceeded=false 时 Reason 为失败原因（引擎网络错误描述或加入超时） */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnJoinRoomResult, bool, bSucceeded, const FString&, Reason);

/**
 * 对局网络入口（需在 DefaultEngine.ini 的 GameMapsSettings.GameInstanceClass 注册）
 *
 * 职责：
 *  - 初始化底层网络版本校验（同步 DefaultGame.ini 的 ProjectVersion 与 C++ 网络协议版本号至 FNetworkVersion），
 *    在握手阶段（StatelessHandshake / NMT_Hello → NMT_Upgrade）由引擎自动拦截版本不一致的客户端
 *  - 提供加入指定地址房间（JoinMatch）的接口，最终结果通过 OnJoinRoomResult 异步通知
 *  - 成功判定：地图加载完成（PostLoadMapWithWorld）且新世界是网络客户端世界，即已收到服务器下发的对局地图
 *  - 失败判定：引擎网络失败（连接拒绝/超时/版本或协议不符等，版本类失败转译为中文提示）、Travel 失败（非法地址等）、超时兜底
 *  - 对局中断线兜底：非加入阶段收到 NetworkFailure（房主返回标题/解散/房主退出、连接丢失、协议校验错位）时自动回主菜单，
 *    避免客户端停在报错黑屏
 */
UCLASS()
class ACTIONDEMO_API UCGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	virtual void OnStart() override;
	virtual void Shutdown() override;

	/**
	 * 主菜单地图路径：在蓝图子类（BP_GameInstance，需在 DefaultEngine.ini 的 GameInstanceClass 注册）的类默认值中配置
	 * 未配置时断线回主菜单会打 UE_LOG Warning 并停在原地（不再在 C++ 中硬编码地图路径）
	 */
	UPROPERTY(EditDefaultsOnly, Category = "MultiplayMenu")
	FString MainMenuMapPath;

	// ---- 联机对局配置（均在 BP_GameInstance 的类默认值中赋值；C++ 不持有任何类路径，未配置时相关入口报错拒绝执行） ----

	/** 协作对局 GameMode 类（填 BP_CoopMatchGameMode）：ActionDemo.HostCoop 命令开局用 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match")
	TSubclassOf<AGameModeBase> CoopMatchGameModeClass;

	/** PvP 对局 GameMode 类（填 BP_PvPMatchGameMode）：ActionDemo.HostPvP 命令开局用 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match")
	TSubclassOf<AGameModeBase> PvPMatchGameModeClass;

	/** 协作对局默认地图（如 /Game/ActionDemo/Maps/Level1）：ActionDemo.HostCoop 未显式传地图参数时使用 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match")
	FString DefaultCoopMatchMap;

	/** PvP 对局默认地图（如 /Game/ActionDemo/Maps/PvpMap）：ActionDemo.HostPvP 未显式传地图参数时使用 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match")
	FString DefaultPvPMatchMap;

	/** 加入指定地址的房间，支持 "IP" 或 "IP:端口"（缺省端口 7777）；返回是否成功发起，最终结果走 OnJoinRoomResult */
	UFUNCTION(BlueprintCallable, Category = "MultiplayMenu")
	bool JoinMatch(const FString& ServerAddress);

	/** 加入房间结果（GameInstance 跨地图存活，成功回调也从这里发出） */
	UPROPERTY(BlueprintAssignable, Category = "MultiplayMenu")
	FOnJoinRoomResult OnJoinRoomResult;

	// ---- 全局音频混音与本地 BGM 配置（均在 BP_GameInstance 类默认值中配置；纯本地播放不走网络） ----

	/** 主混音器（填 SM_Main） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Mix")
	TObjectPtr<USoundMix> MainSoundMix;

	/** 主音量类（填 SC_Master，覆盖自身及全部子 SoundClass） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Mix")
	TObjectPtr<USoundClass> MasterSoundClass;

	/** 背景音乐音量类（填 SC_BGM，挂在 SC_Master 下） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Mix")
	TObjectPtr<USoundClass> BGMSoundClass;

	/** 音效音量类（填 SC_SFX，挂在 SC_Master 下） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Mix")
	TObjectPtr<USoundClass> SFXSoundClass;

	/** 主菜单 BGM（进入 MainMenuMapPath 时自动播放，可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|BGM")
	TObjectPtr<USoundBase> MainMenuBGM;

	/** 关卡探索 / 等待开战 BGM（WaitingForPlayers / Countdown 阶段播放，可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|BGM")
	TObjectPtr<USoundBase> ExplorationBGM;

	/** 战斗 BGM（InProgress 阶段播放，可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|BGM")
	TObjectPtr<USoundBase> CombatBGM;

	/** 胜利结算 BGM（CoopVictory / SingleVictory / PvpFinished 播放，可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|BGM")
	TObjectPtr<USoundBase> VictoryBGM;

	/** 失败结算 BGM（CoopDefeat 播放，可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|BGM")
	TObjectPtr<USoundBase> DefeatBGM;

	/** BGM 切换默认淡入淡出时长（秒） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|BGM", meta = (ClampMin = "0.0"))
	float BGMFadeDuration = 1.0f;

	/** 将 UCGameUserSettings 中的 Master/BGM/SFX 音量立即应用到当前世界的 SoundMix */
	UFUNCTION(BlueprintCallable, Category = "Audio")
	void ApplyAudioVolumes();

	/** 切换本地播放的 BGM（同音轨不重头播；传入空资产则淡出停止；FadeTime < 0 使用 BGMFadeDuration） */
	UFUNCTION(BlueprintCallable, Category = "Audio|BGM")
	void PlayBGM(USoundBase* NewBGM, float FadeTime = -1.0f);

	/** 淡出并停止当前 BGM（FadeTime < 0 使用 BGMFadeDuration） */
	UFUNCTION(BlueprintCallable, Category = "Audio|BGM")
	void StopBGM(float FadeTime = -1.0f);

	/** 按对局阶段切换本地 BGM（BossIntro 淡出让位于 CG 音轨，其余阶段按槽位切换） */
	UFUNCTION(BlueprintCallable, Category = "Audio|BGM")
	void UpdateBGMForMatchPhase(EMatchPhase Phase);

private:
	UFUNCTION()
	void HandleSettingsApplied();

	void ApplyAudioVolumesForWorld(UWorld* TargetWorld);
	void SyncBGMForWorld(UWorld* TargetWorld);
	bool IsMainMenuWorld(const UWorld* TargetWorld) const;

	void HandlePostLoadMap(UWorld* LoadedWorld);
	void HandleEngineNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
	void HandleEngineTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& FailureString);
	void HandleJoinTimeout();

	/** 对局中断线兜底：回主菜单（房主解散/退出、连接丢失时客户端自动离开报错黑屏） */
	void ReturnToMainMenuAfterDisconnect();

	void FinishJoin(bool bSucceeded, const FString& Reason);

	/** 正在等待加入结果（发起后置位，出结果后复位，防止误响应后续的网络失败） */
	bool bWaitingJoinResult = false;

	/** 已在返回主菜单的旅途中（防止断线处理与自己主动离开的旅行重复触发） */
	bool bReturningToMainMenu = false;

	FTimerHandle JoinTimeoutHandle;

	/** 已推入 MainSoundMix 的世界（跨图切换新世界时重新推入） */
	TWeakObjectPtr<UWorld> SoundMixPushedWorld;

	/** 当前正在播放的本地 BGM 音频组件 */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> BGMComponent;

	/** 当前 BGM 对应的声音资产（同曲防重播） */
	UPROPERTY(Transient)
	TObjectPtr<USoundBase> CurrentBGMSound;
};
