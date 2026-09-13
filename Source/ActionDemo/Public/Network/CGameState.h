// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "CGameState.generated.h"

class ACBaseEnemyCharacter;
class APlayerState;

/** 联机对局模式（由各模式 GameMode 在 InitGameState 写入，复制给所有客户端） */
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
	PvpFinished        // PvP：一方倒地（胜者见 WinnerPlayerState，空为同归于尽）
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMatchPhaseChanged, EMatchPhase, NewPhase);
/** 区域重置倒计时广播（值变化即推；服务器本端即时触发，客户端在 OnRep 时触发） */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnRegionResetCountdownChanged, float, TimeRemaining, float, TotalDuration);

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

	/** 协作模式的 Boss（HUD 血条读取其复制属性；未生成/非协作返回空） */
	UFUNCTION(BlueprintPure, Category = "Match")
	ACBaseEnemyCharacter* GetBossEnemy() const { return BossEnemy; }

	UFUNCTION(BlueprintPure, Category = "Match")
	int32 GetCountdownSeconds() const { return CountdownSeconds; }

	UFUNCTION(BlueprintPure, Category = "Match")
	float GetRegionResetCountdown() const { return RegionResetCountdown; }

	UFUNCTION(BlueprintPure, Category = "Match")
	float GetRegionResetCountdownTotal() const { return RegionResetCountdownTotal; }

	// -------------------------------------------------------------------
	// 写入接口（仅服务器，由对局 GameMode 调用）
	// -------------------------------------------------------------------
	void SetMatchMode(EMatchMode InMode);
	void SetMatchPhase(EMatchPhase InPhase);
	void SetWinnerPlayerState(APlayerState* InWinner);
	void SetBossEnemy(ACBaseEnemyCharacter* InBoss);
	void SetCountdownSeconds(int32 InSeconds);

	/** 区域重置倒计时（仅服务器）：Remaining>0 = 全灭重来倒计时进行中；清零/结束由 GameMode 推 0 */
	void SetRegionResetCountdown(float TimeRemaining, float TotalDuration);

	/** 阶段变化广播（服务器本端即时触发；客户端在 OnRep 时触发） */
	UPROPERTY(BlueprintAssignable)
	FOnMatchPhaseChanged OnMatchPhaseChanged;

	/** 区域重置倒计时广播（消费端绑定后需自行补读当前值，防错过早于绑定的变化） */
	UPROPERTY(BlueprintAssignable)
	FOnRegionResetCountdownChanged OnRegionResetCountdownChanged;

protected:
	UFUNCTION()
	void OnRep_MatchPhase();

	UFUNCTION()
	void OnRep_RegionResetCountdown();

	UPROPERTY(Replicated)
	EMatchMode MatchMode = EMatchMode::Single;

	UPROPERTY(ReplicatedUsing = OnRep_MatchPhase)
	EMatchPhase MatchPhase = EMatchPhase::WaitingForPlayers;

	UPROPERTY(Replicated)
	TObjectPtr<APlayerState> WinnerPlayerState;

	UPROPERTY(Replicated)
	TObjectPtr<ACBaseEnemyCharacter> BossEnemy;

	UPROPERTY(Replicated)
	int32 CountdownSeconds = 0;

	/** 区域重置倒计时剩余秒数（0 = 无重置进行中）；经 OnRep 广播到全端 */
	UPROPERTY(ReplicatedUsing = OnRep_RegionResetCountdown)
	float RegionResetCountdown = 0.0f;

	/** 倒计时总时长（RegionFailResetDelay，供消费端算百分比） */
	UPROPERTY(Replicated)
	float RegionResetCountdownTotal = 0.0f;
};
