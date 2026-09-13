// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Network/CMatchGameMode.h"
#include "ACCoopMatchGameMode.generated.h"

class ACBaseEnemyCharacter;
class ACBossEnemy;
class ACCoopRegion;

/**
 * 协作讨伐 Boss 对局（最多 4 人）——多区域检查点制
 *  - 关卡按序号摆放 ACCoopRegion（Boss 生成点 + 复活点 + 开战区）：
 *      全员进入当前区域开战区 → 自动倒计时 → 生成该区域 Boss
 *      Boss 被击杀 → 区域通关：死亡队友在本区域复活点归队（就近复活），推进到下一区域
 *      全员倒下 → 区域失败：Team Failed 短暂提示后全队在本区域复活点重来，Boss 重置
 *  - 最后一个区域通关 → CoopVictory（结算页两端显示）
 *  - RestartMatch（旅行重开）保留为控制台调试后门
 */
UCLASS()
class ACTIONDEMO_API ACCoopMatchGameMode : public ACMatchGameMode
{
	GENERATED_BODY()

public:
	ACCoopMatchGameMode();

protected:
	virtual EMatchMode GetMatchMode() const override { return EMatchMode::Coop; }
	virtual int32 GetMatchMaxPlayers() const override { return 4; }
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartCombat() override;
	virtual void HandlePlayerDeath(ACPlayerState* DeadPlayer) override;

	virtual ACBaseEnemyCharacter* SpawnBoss();

	UPROPERTY(EditDefaultsOnly, Category = "Match|Boss")
	TSubclassOf<ACBaseEnemyCharacter> BossClass;

	UPROPERTY(EditDefaultsOnly, Category = "Match|Boss")
	float PerExtraPlayerHealthScale = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match|Region")
	float RegionFailResetDelay = 2.0f;

private:
	struct FCoopRegionInfo
	{
		FVector ArenaCenter = FVector::ZeroVector;
		float ArenaRadius = 900.0f;
		FTransform BossSpawn = FTransform::Identity;
		FTransform ReviveSpawn = FTransform::Identity;
		TSubclassOf<ACBaseEnemyCharacter> BossClass = nullptr;
	};

	void CacheRegions();
	const FCoopRegionInfo* GetCurrentRegion() const;
	void CheckArenaEnter();
	void HandleRegionCleared();
	void ResetCurrentRegion();
	void ReviveDeadPlayersAt(const FTransform& SpawnTransform);
	void DestroyCurrentBoss();
	void HandleBossDeadTagChanged(TWeakObjectPtr<ACBaseEnemyCharacter> BossWeak, const FGameplayTag Tag, int32 NewCount);

	TArray<FCoopRegionInfo> Regions;
	int32 CurrentRegionIndex = 0;

	FTimerHandle ArenaCheckTimerHandle;
	FTimerHandle RegionResetTimerHandle;
	FDelegateHandle BossDeadDelegateHandle;

	/** 区域重置截止时间（WorldTimeSeconds）；>0 = 倒计时推送中，重置完成/区域通关时清零 */
	double RegionResetEndTime = 0.0;

	/** 把区域重置倒计时推给 GameState（复制 + 全端广播），0.5s 循环器调用 */
	void PushRegionResetCountdown();
};
