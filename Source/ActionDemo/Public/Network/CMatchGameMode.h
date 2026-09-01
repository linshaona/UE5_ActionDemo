// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Games/CGameMode.h"
#include "GameplayTagContainer.h"
#include "Network/CGameState.h"
#include "UObject/ObjectKey.h"
#include "CMatchGameMode.generated.h"

class ACPlayerState;

/**
 * 联机对局模式基类（Listen Server，子类：CPvPMatchGameMode / CCoopMatchGameMode）
 *
 * 职责：
 *  - 使用 ACGameState 承载对局状态（模式/阶段/倒计时/Boss/胜者），复制给所有客户端
 *  - PreLogin 限制最大人数；PostLogin 分配队伍号（ACPlayerState::TeamId）
 *  - 开局流程：BeginMatch（控制台命令或满员自动）→ 倒计时 → StartCombat（子类生成 Boss 等）
 *  - 死亡响应（Status.Dead 标签监听）：协作 = 延时重生 + 全灭判负；PvP = 存活方获胜
 *  - 出生点：优先选择带队伍标签的 PlayerStart（缺省回落引擎默认选择）
 *
 * 控制台入口见 Network/CNetCommands.h
 */
UCLASS(Abstract)
class ACTIONDEMO_API ACMatchGameMode : public ACGameMode
{
	GENERATED_BODY()

public:
	ACMatchGameMode();

	virtual void InitGameState() override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual AActor* FindPlayerStart_Implementation(AController* Player, const FString& IncomingName) override;

	/** 房主开局：等待中 → 倒计时（满员自动或 ActionDemo.BeginMatch） */
	UFUNCTION(BlueprintCallable, Category = "Match")
	virtual void BeginMatch();

protected:
	// -------------------------------------------------------------------
	// 模式声明（子类覆写）
	// 注意：UObject 体系不允许纯虚函数（UHT 代码生成需要实例化 CDO），这里给默认实现
	// -------------------------------------------------------------------
	virtual EMatchMode GetMatchMode() const { return EMatchMode::Single; }
	virtual int32 GetMatchMaxPlayers() const { return 4; }
	/** 各队伍的初始出生点 PlayerStart 标签（返回 None 则用引擎默认选择） */
	virtual FName GetSpawnPointTagForTeam(int32 TeamId) const { return NAME_None; }

	// -------------------------------------------------------------------
	// 开局流程
	// -------------------------------------------------------------------
	/** 倒计时结束进入战斗（子类 override 追加生成 Boss 等逻辑后调用 Super） */
	UFUNCTION(BlueprintCallable, Category = "Match")
	virtual void StartCombat();

	/** 结束对局并广播结果（幂等：已结束的对局不会重复结算） */
	void FinishMatch(EMatchPhase ResultPhase, APlayerState* Winner = nullptr);

	// -------------------------------------------------------------------
	// 死亡与重生
	// -------------------------------------------------------------------
	/** 玩家死亡（Status.Dead 标签出现）时的模式差异处理，子类覆写（默认什么都不做） */
	virtual void HandlePlayerDeath(ACPlayerState* DeadPlayer) {}

	/** 服务端延时重生：倒计时结束清除死亡状态并 RestartPlayer（销毁旧 pawn、按出生点重生成） */
	void ScheduleRespawn(APlayerController* PC);

	/** 全体玩家是否均已死亡（依据各 PlayerState ASC 的 Status.Dead 标签） */
	bool AreAllPlayersDead() const;

	ACGameState* GetMatchState() const;

	// -------------------------------------------------------------------
	// 对局配置
	// -------------------------------------------------------------------
	/** 开局倒计时时长（秒） */
	UPROPERTY(EditDefaultsOnly, Category = "Match")
	float CountdownDuration = 5.0f;

	/** 重生延时（秒） */
	UPROPERTY(EditDefaultsOnly, Category = "Match")
	float RespawnDelay = 3.0f;

public:
	/** 重生延时访问器（死亡 UI 倒计时提示用） */
	UFUNCTION(BlueprintPure, Category = "Match")
	float GetRespawnDelay() const { return RespawnDelay; }

protected:
	/** 满员后自动开局（PvP 满 2 人即开；协作默认由房主手动 BeginMatch，等人到齐） */
	UPROPERTY(EditDefaultsOnly, Category = "Match")
	bool bAutoBeginWhenFull = false;

private:
	void AssignTeamId(APlayerController* PC);
	void RegisterDeathListener(APlayerController* PC);
	void UpdateCountdown();

	/** 以下两个由 lambda 转发调用（UE5.8 委托不接受 payload 绑定） */
	void HandleDeadTagChanged(TWeakObjectPtr<ACPlayerState> DeadPlayerPS, const FGameplayTag Tag, int32 NewCount);
	void ExecuteRespawn(TWeakObjectPtr<APlayerController> PCWeak);

	/** 各玩家的死亡标签监听句柄（Logout 时解绑） */
	TMap<TObjectKey<APlayerController>, FDelegateHandle> DeathDelegateHandles;

	/** 待重生定时器（玩家倒下未重生期间） */
	TMap<TObjectKey<APlayerController>, FTimerHandle> PendingRespawnTimers;

	FTimerHandle CountdownTimerHandle;
};
