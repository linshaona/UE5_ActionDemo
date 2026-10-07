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
 *  - 死亡响应（Status.Dead 标签监听）：多人不复活，倒下即入旁观（ASpectatorPawn 自由飞行）；协作全灭判负，PvP 延迟判胜负
 *  - 房主重新挑战（RestartMatch）：ServerTravel 重开本局，全员重连后自动倒计时开局（?AutoBegin=N）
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
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual AActor* FindPlayerStart_Implementation(AController* Player, const FString& IncomingName) override;

	/** 房主开局：等待中 → 倒计时（满员自动或 ActionDemo.BeginMatch） */
	UFUNCTION(BlueprintCallable, Category = "Match")
	virtual void BeginMatch();

	/** 房主重新挑战：以当前模式 ServerTravel 重开本局（客户端自动跟随）；全员重连后自动倒计时开局（仅服务器有效） */
	UFUNCTION(BlueprintCallable, Category = "Match")
	void RestartMatch();

	// -------------------------------------------------------------------
	// 死亡/复活策略（single 基类默认行为的联机覆盖）：对局内不本地自复活，
	// 死亡结算由对局逻辑接管（coop=全倒区域重置/检查点复活，PvP=延迟判定）
	// -------------------------------------------------------------------
	virtual float GetRespawnCountdown(const APlayerController* ForPC) const override;
	virtual bool RequestPlayerRespawn(APlayerController* ForPC) override;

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

	/** GameState 全员确认重开的服务器落点：以当前模式 ServerTravel 重开（双方确认重开流程） */
	UFUNCTION()
	void HandleAllRematchConfirmed();

	// -------------------------------------------------------------------
	// 死亡与重生
	// -------------------------------------------------------------------
	/** 玩家死亡（Status.Dead 标签出现）时的模式差异处理，子类覆写（默认什么都不做）；多人不复活，倒下保持到对局结束 */
	virtual void HandlePlayerDeath(ACPlayerState* DeadPlayer) {}

	/** 全体玩家是否均已死亡（依据各 PlayerState ASC 的 Status.Dead 标签） */
	bool AreAllPlayersDead() const;

	ACGameState* GetMatchState() const;

	// -------------------------------------------------------------------
	// 对局配置
	// -------------------------------------------------------------------
	/** 对局玩家 Pawn 类：外观/动画/输入映射配置在 BP 资产上，须在蓝图子类（BP_CoopMatchGameMode / BP_PvPMatchGameMode 等）的类默认值中配置；未配置回落 C++ 类并打警告 */
	UPROPERTY(EditDefaultsOnly, Category = "Match|Classes")
	TSubclassOf<APawn> MatchPawnClass;

	/** 对局 PlayerController 类：Enhanced Input 映射配置在 BP 资产上，须在蓝图子类的类默认值中配置；未配置回落 C++ 类并打警告 */
	UPROPERTY(EditDefaultsOnly, Category = "Match|Classes")
	TSubclassOf<APlayerController> MatchPlayerControllerClass;

	/** 开局倒计时时长（秒） */
	UPROPERTY(EditDefaultsOnly, Category = "Match")
	float CountdownDuration = 5.0f;

	/** 重新挑战后等待全员重连的兜底超时（秒）：到点按当前在线人数直接开局，防止有人没连回卡死 */
	UPROPERTY(EditDefaultsOnly, Category = "Match")
	float AutoBeginWaitTimeout = 10.0f;

protected:
	/** 满员后自动开局（PvP 满 2 人即开；协作默认由房主手动 BeginMatch，等人到齐） */
	UPROPERTY(EditDefaultsOnly, Category = "Match")
	bool bAutoBeginWhenFull = false;

private:
	void AssignTeamId(APlayerController* PC);
	void RegisterDeathListener(APlayerController* PC);
	void UpdateCountdown();

	/** 下一个玩家加入序号（PostLogin 递增；GameMode 随对局旅行重建，重开自然归 1） */
	int32 NextJoinNumber = 1;

	/** 把蓝图子类配置的 MatchPawnClass / MatchPlayerControllerClass 应用到框架默认类；未配置回落 C++ 原生类并打警告（InitGame 中调用） */
	void ApplyConfiguredClasses();

	/** 由 lambda 转发调用（UE5.8 委托不接受 payload 绑定） */
	void HandleDeadTagChanged(TWeakObjectPtr<ACPlayerState> DeadPlayerPS, const FGameplayTag Tag, int32 NewCount);

	/** 各玩家的死亡标签监听句柄（Logout 时解绑） */
	TMap<TObjectKey<APlayerController>, FDelegateHandle> DeathDelegateHandles;

	FTimerHandle CountdownTimerHandle;

	// -------------------------------------------------------------------
	// 重新挑战的自动开局（?AutoBegin=N 旅行选项）
	// -------------------------------------------------------------------
	/** 期望重连人数（>0 表示本次是重新挑战旅行，全员重连即自动倒计时开局） */
	int32 ExpectedAutoBeginPlayers = 0;

	FTimerHandle AutoBeginTimeoutTimerHandle;
};
