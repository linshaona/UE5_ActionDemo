// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameplayTagContainer.h"
#include "Network/CGameState.h"
#include "UObject/ObjectKey.h"
#include "CGameMode.generated.h"

class ACBaseEnemyCharacter;
class ACBossEnemy;
class ACCoopRegion;
class ACPlayerState;
class AController;
class APlayerController;
class UAnimMontage;

/**
 * 单机基类，同时也是区域作战流程基类。
 *
 * single = 完整玩法：ACGameState + 区域收集/进圈/流送/预置敌人认领/检查点复活。
 * 联机对局在其上扩展：CMatchGameMode 负责人数/队伍/重开，Coop 复用区域流程并补人数缩放与狂暴，
 * PvP 不使用区域流程。
 */
UCLASS()
class ACTIONDEMO_API ACGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACGameMode();

	virtual void InitGameState() override;
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;

	/** 死亡 UI 的复活倒计时取值：single 默认倒计时后进入区域重置/检查点复活；联机对局覆盖为 0 */
	virtual float GetRespawnCountdown(const APlayerController* ForPC) const;

	/** Single 复活请求：进入当前区域重载；无区域流程时保留旧的出生点复活 */
	virtual bool RequestPlayerRespawn(APlayerController* ForPC);

	/** 进入当前区域开战圈并完成内容加载/敌人认领后，自动进入倒计时 */
	UFUNCTION(BlueprintCallable, Category = "Region")
	virtual void BeginMatch();

	/**
	 * 跳过当前 Boss 入场 CG（服务器结算：任一玩家跳过即全端结束演出，进入开战倒计时）。
	 * 客户端入口经 ACPlayerController::ServerSkipBossIntro 上报；不在 BossIntro 阶段时为空操作
	 */
	UFUNCTION(BlueprintCallable, Category = "Region")
	void SkipBossIntro();

protected:
	virtual EMatchMode GetMatchMode() const { return EMatchMode::Single; }
	virtual bool UsesRegionFlow() const { return GetMatchMode() != EMatchMode::PvP; }

	/** 区域内所有可参战玩家是否都进入开战圈（single 实际等价于本地单玩家） */
	bool AreArenaPlayersReady() const;

	/** 全灭到区域重置的等待时长：single 由死亡 UI 倒计时后触发，默认 0；coop 覆写为 2s */
	virtual float GetRegionResetDelay() const { return 0.0f; }

	/** 玩家死亡的模式差异入口：Single 不自动重置，等待死亡 UI 请求；Coop 全灭自动重置 */
	virtual void HandlePlayerDeath(ACPlayerState* DeadPlayer);

	/** 区域预置敌人认领完成后的模式扩展点（Coop：Boss 人数血量缩放） */
	virtual void HandleRegionEnemiesClaimed(const TArray<ACBaseEnemyCharacter*>& Enemies, const TArray<ACBossEnemy*>& Bosses) {}

	/** 区域敌人死亡后的模式扩展点（Coop：Boss 减员狂暴） */
	virtual void HandleRegionEnemyDied(ACBaseEnemyCharacter* DeadEnemy, bool bBoss) {}

	/** 倒计时结束：解除待战并进入战斗 */
	UFUNCTION(BlueprintCallable, Category = "Region")
	virtual void StartCombat();

	/** 结束对局并广播结果（幂等） */
	void FinishMatch(EMatchPhase ResultPhase, APlayerState* Winner = nullptr);

	bool AreAllPlayersDead() const;
	ACGameState* GetMatchState() const;

	/** Single 死亡 UI 倒计时秒数；到点后请求重载当前区域并回检查点 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Single")
	float SingleRespawnDelay{5.0f};

	/** 区域进入倒计时时长（秒） */
	UPROPERTY(EditDefaultsOnly, Category = "Region")
	float CountdownDuration = 5.0f;

private:
	struct FRegionInfo
	{
		TWeakObjectPtr<ACCoopRegion> Region;
		FVector ArenaCenter = FVector::ZeroVector;
		float ArenaRadius = 900.0f;
		FTransform ReviveSpawn = FTransform::Identity;
		TObjectPtr<UAnimMontage> BossIntroMontage;
		float BossIntroDuration = 0.0f;
	};

	struct FRegionEnemyBinding
	{
		TWeakObjectPtr<ACBaseEnemyCharacter> Enemy;
		FDelegateHandle Handle;
		bool bBoss = false;
	};

	void CacheRegions();
	const FRegionInfo* GetCurrentRegion() const;
	void CheckArenaEnter();
	TArray<ACBaseEnemyCharacter*> FindRegionEnemies(const FRegionInfo& Region) const;
	bool ClaimRegionEnemies();
	void ReleaseRegionEnemies();
	void ClearRegionEnemyRegistry(bool bReleaseAlive);
	void HandleRegionEnemyDiedInternal(TWeakObjectPtr<ACBaseEnemyCharacter> EnemyWeak, const FGameplayTag Tag, int32 NewCount);
	void HandleRegionCleared();
	void BeginRegionReset(float Delay);
	void ResetCurrentRegion();
	void FinishRegionResetWhenLoaded();
	void ReviveDeadPlayersAt(const FTransform& SpawnTransform);
	void PushRegionResetCountdown();
	void UpdateCountdown();

	/** 区域首进的 Boss 入场 CG：进圈认领完成后进入 BossIntro 阶段（无演出配置/无编队 Boss 返回 false 直开倒计时） */
	bool TryBeginBossIntro();

	/** CG 结束（播完/被跳过）：进入开战倒计时（各端经阶段广播恢复视角与输入） */
	void EndBossIntro();
	void RegisterDeathListener(APlayerController* PC);
	void HandleDeadTagChanged(TWeakObjectPtr<ACPlayerState> DeadPlayerPS, const FGameplayTag Tag, int32 NewCount);

	TArray<FRegionInfo> Regions;
	TArray<FRegionEnemyBinding> RegionEnemies;
	int32 CurrentRegionIndex = 0;

	/** 本局已播过入场 CG 的区域（首进才播；失败重载重打不播；重开旅行重建 GM 自然清空） */
	TSet<int32> IntroPlayedRegions;

	bool bRegionEnemiesClaimed = false;
	bool bRegionResetPending = false;

	double RegionResetEndTime = 0.0;
	float RegionResetTotalDuration = 0.0f;

	FTimerHandle ArenaCheckTimerHandle;
	FTimerHandle CountdownTimerHandle;
	FTimerHandle RegionResetTimerHandle;
	FTimerHandle RegionResetPollTimerHandle;
	FTimerHandle BossIntroTimerHandle;
	TMap<TObjectKey<APlayerController>, FDelegateHandle> DeathDelegateHandles;
};
