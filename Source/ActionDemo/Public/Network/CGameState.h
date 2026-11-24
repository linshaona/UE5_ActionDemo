// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "CGameState.generated.h"

class ACBaseEnemyCharacter;
class APlayerState;
class ULevel;
class ULevelStreamingDynamic;

/** 对局模式（Single/Coop/PvP；由 GameMode 在 InitGameState 写入，复制给所有客户端） */
UENUM(BlueprintType)
enum class EMatchMode : uint8
{
	Single,  // 单机（默认 BP_Gamemode，无对局流程）
	PvP,     // 1v1 对战
	Coop     // 协作讨伐 Boss（最多 4 人）
};

/** 对局阶段 */
UENUM(BlueprintType)
enum class EMatchPhase : uint8
{
	WaitingForPlayers, // 开房等待中（客户端可随时加入）
	Countdown,         // 开局倒计时（CountdownSeconds 逐秒递减）
	InProgress,        // 战斗进行中
	CoopVictory,       // 协作：Boss 被讨伐
	CoopDefeat,        // 协作：全队倒地
	PvpFinished,       // PvP：一方倒地（胜者见 WinnerPlayerState，空为同归于尽）
	SingleVictory,     // 单机：最终区域通关（暂无专属结算页，追加在枚举尾部避免影响已有资产）
	BossIntro          // Boss 入场 CG（区域内容加载/预置敌人认领完成之后、开战倒计时之前；仅区域首进触发，重进/重置不播）
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMatchPhaseChanged, EMatchPhase, NewPhase);
/** 区域重置倒计时广播（值变化即推；服务器本端即时触发，客户端在 OnRep 时触发） */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnRegionResetCountdownChanged, float, TimeRemaining, float, TotalDuration);
/** 重开确认集合变化（服务器本端即时触发，客户端在 OnRep 时触发；消费端用 IsRematchConfirmed 查询具体状态） */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnRematchConfirmationChanged);
/** 全员确认重开（仅服务器本地广播：GameMode 订阅后发起 ServerTravel 重开，客户端不触发） */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnAllRematchConfirmed);

/**
 * 联机对局状态（服务器权威 → 复制全端）
 * 客户端 HUD（UCMatchOverlayWidget）完全由本状态驱动：模式、阶段、倒计时、Boss 与胜者
 */
UCLASS()
class ACTIONDEMO_API ACGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	ACGameState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// -------------------------------------------------------------------
	// 读取接口（全端可用）
	// -------------------------------------------------------------------
	UFUNCTION(BlueprintPure, Category = "Match")
	EMatchMode GetMatchMode() const { return MatchMode; }

	UFUNCTION(BlueprintPure, Category = "Match")
	EMatchPhase GetMatchPhase() const { return MatchPhase; }

	UFUNCTION(BlueprintPure, Category = "Match")
	APlayerState* GetWinnerPlayerState() const { return WinnerPlayerState; }

	/** 本区域登记的 Boss 编队（HUD 血条容器逐只读取复制属性；未认领时为空）。纯 C++ 接口（TObjectPtr 数组不能暴露给蓝图） */
	const TArray<TObjectPtr<ACBaseEnemyCharacter>>& GetBossEnemies() const { return BossEnemies; }

	/** 兼容旧单 Boss 语义：返回第一只未挂 Status.Dead 的编队成员，全灭/无 ASC 退回首只 */
	UFUNCTION(BlueprintPure, Category = "Match")
	ACBaseEnemyCharacter* GetBossEnemy() const;

	/** 区域对局的 Boss 血条由已认领编队和战斗阶段决定。 */
	bool HasRegionEncounter() const;

	UFUNCTION(BlueprintPure, Category = "Match")
	int32 GetCountdownSeconds() const { return CountdownSeconds; }

	UFUNCTION(BlueprintPure, Category = "Match")
	float GetRegionResetCountdown() const { return RegionResetCountdown; }

	UFUNCTION(BlueprintPure, Category = "Match")
	float GetRegionResetCountdownTotal() const { return RegionResetCountdownTotal; }

	/** 当前已进入的区域序号（驱动全端区域内容流送；-1 = 尚未进入任何区域） */
	UFUNCTION(BlueprintPure, Category = "Match")
	int32 GetReplicatedRegionIndex() const { return ReplicatedRegionIndex; }

	/**
	 * 指定区域的子关卡内容在本端是否就绪（GameMode 开局门禁用）：
	 * 区域未配置子关卡（或加载失败放弃）= 就绪；已配置 = 对应流送实例已加入世界并可见
	 */
	bool IsRegionContentLoaded(int32 RegionIndex) const;

	const ULevel* GetRegionStreamingLevel(int32 RegionIndex) const;
	bool IsRegionStreamingLevel(const ULevel* Level) const;

	/**
	 * 获取指定区域当前已加载动态子关卡对应的 StreamingWorld（供 Boss 入场 CG 的
	 * ULevelSequencePlayer::SetSourceActorContext 解析重命名子关卡内的 Possessable）；
	 * 未加载或无子关卡时返回 nullptr
	 */
	UWorld* GetRegionStreamingWorld(int32 RegionIndex) const;

	/** 本玩家是否已确认重开（结果页 UI 用；跨端可用，客户端读的是复制集合） */
	UFUNCTION(BlueprintPure, Category = "Match")
	bool IsRematchConfirmed(APlayerState* InPlayer) const;

	// -------------------------------------------------------------------
	// 写入接口（仅服务器，由对局 GameMode 调用）
	// -------------------------------------------------------------------
	void SetMatchMode(EMatchMode InMode);
	void SetMatchPhase(EMatchPhase InPhase);
	void SetWinnerPlayerState(APlayerState* InWinner);
	void SetBossEnemies(const TArray<ACBaseEnemyCharacter*>& InBosses);
	void SetCountdownSeconds(int32 InSeconds);

	/** 区域重置倒计时（仅服务器）：Remaining>0 = 全灭重来倒计时进行中；清零/结束由 GameMode 推 0 */
	void SetRegionResetCountdown(float TimeRemaining, float TotalDuration);

	/**
	 * 重开对局确认（仅服务器）：登记该玩家的重开意愿并广播变化；
	 * 校验：处于结果阶段（PvpFinished / CoopVictory）且未重复确认。
	 * 全员（PlayerArray）都确认时广播 OnAllRematchConfirmed，由 GameMode 发起重开旅行
	 */
	void AddRematchConfirmation(APlayerState* InPlayer);

	/** 清空重开确认（仅服务器）：阶段离开结果态时防御性调用 */
	void ClearRematchConfirmations();

	/**
	 * 进入区域（仅服务器，GM 进圈判定时调用）。全端同步入口雾门与已进入区域的子关卡。
	 */
	void SetReplicatedRegionIndex(int32 NewIndex);

	/** 当前待挑战区域。各端在玩家进圈前加载它的子关卡。 */
	void SetPreloadedRegionIndex(int32 NewIndex);

	/** 登记已通关区域，由各端打开对应的出口雾门。仅服务器调用。 */
	void MarkRegionCleared(int32 RegionIndex);

	/**
	 * 重载当前区域子关卡（仅服务器发起）：服务端立即卸载并重新加载；
	 * 客户端经可靠 multicast 执行同一操作，用于恢复全部预置敌人
	 */
	void ReloadRegion(int32 RegionIndex);

	/** 阶段变化广播（服务器本端即时触发；客户端在 OnRep 时触发） */
	UPROPERTY(BlueprintAssignable)
	FOnMatchPhaseChanged OnMatchPhaseChanged;

	/** 区域重置倒计时广播（消费端绑定后需自行补读当前值，防错过早于绑定的变化） */
	UPROPERTY(BlueprintAssignable)
	FOnRegionResetCountdownChanged OnRegionResetCountdownChanged;

	/** 重开确认集合变化广播（服务器本端即时、客户端 OnRep；UI 据此刷新“等待对方确认/对方想要再来一次”） */
	UPROPERTY(BlueprintAssignable)
	FOnRematchConfirmationChanged OnRematchConfirmationChanged;

	/** 全员确认重开（仅服务器：GameMode 订阅后 RestartMatch） */
	UPROPERTY(BlueprintAssignable)
	FOnAllRematchConfirmed OnAllRematchConfirmed;

protected:
	UFUNCTION()
	void OnRep_MatchPhase();

	UFUNCTION()
	void OnRep_RegionResetCountdown();

	UFUNCTION()
	void OnRep_RematchConfirmedPlayers();

	UFUNCTION()
	void OnRep_RegionStreamingIndices();

	UFUNCTION()
	void OnRep_ClearedRegionIndices();

	UPROPERTY(Replicated)
	EMatchMode MatchMode = EMatchMode::Single;

	UPROPERTY(ReplicatedUsing = OnRep_MatchPhase)
	EMatchPhase MatchPhase = EMatchPhase::WaitingForPlayers;

	UPROPERTY(Replicated)
	TObjectPtr<APlayerState> WinnerPlayerState;

	/** 本区域 Boss 编队（认领时整体登记，区域通关/重置时清空；顺序与 HUD 血条条目一一对应） */
	UPROPERTY(Replicated)
	TArray<TObjectPtr<ACBaseEnemyCharacter>> BossEnemies;

	UPROPERTY(Replicated)
	int32 CountdownSeconds = 0;

	/** 区域重置倒计时剩余秒数（0 = 无重置进行中）；经 OnRep 广播到全端 */
	UPROPERTY(ReplicatedUsing = OnRep_RegionResetCountdown)
	float RegionResetCountdown = 0.0f;

	/** 倒计时总时长（RegionFailResetDelay，供消费端算百分比） */
	UPROPERTY(Replicated)
	float RegionResetCountdownTotal = 0.0f;

	/** 已确认重开的玩家集合（服务器权威 → 复制全端；阶段离开结果态时清空） */
	UPROPERTY(ReplicatedUsing = OnRep_RematchConfirmedPlayers)
	TArray<TObjectPtr<APlayerState>> RematchConfirmedPlayers;

	/** 玩家当前已进入的区域序号（GM 进圈判定时写入）。 */
	UPROPERTY(ReplicatedUsing = OnRep_RegionStreamingIndices)
	int32 ReplicatedRegionIndex = -1;

	/** GM 在开局或通关推进时公布的待挑战区域。 */
	UPROPERTY(ReplicatedUsing = OnRep_RegionStreamingIndices)
	int32 PreloadedRegionIndex = -1;

	/** 记录本局已通关的区域，供复活中的玩家及后加入的客户端同步出口。 */
	UPROPERTY(ReplicatedUsing = OnRep_ClearedRegionIndices)
	TArray<int32> ClearedRegionIndices;

	/** 区域重载代数：仅用于生成唯一流送实例名，不复制（触发时机由 multicast 显式下发） */
	int32 RegionReloadSerial = 0;

	/** 保留已进入区域和待挑战区域的流送实例，卸载其余实例。 */
	void ApplyRegionStreaming();
	void LoadRegionIfNeeded(int32 RegionIndex);

	/** 本端卸载并重新加载指定区域；Serial 只用于生成唯一流送实例名，防止旧实例尚未移除时命名冲突 */
	void ReloadRegionLocal(int32 RegionIndex, int32 Serial);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastReloadRegion(int32 RegionIndex, int32 Serial);

	/** 已加载/加载中的区域流送实例（本端本地状态；弱引用，随流送对象卸载自然失效） */
	TMap<int32, TWeakObjectPtr<ULevelStreamingDynamic>> LoadedRegionLevels;
};
