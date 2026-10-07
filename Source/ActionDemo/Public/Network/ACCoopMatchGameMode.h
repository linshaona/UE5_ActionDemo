// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Network/ACCoopRegion.h"
#include "Network/CMatchGameMode.h"
#include "ACCoopMatchGameMode.generated.h"

class ACBaseEnemyCharacter;
class ACBossEnemy;
class UGameplayEffect;

/**
 * 协作讨伐 Boss 对局（最多 4 人）——多区域检查点制
 *  - 关卡按序号摆放 ACCoopRegion（Boss 编队生成点 + 复活点 + 开战区）：
 *      全员进入当前区域开战区 → 自动倒计时 → 生成该区域 Boss 编队（主 Boss + ExtraBosses，见 ACCoopRegion）
 *      编队全灭 → 区域通关：死亡队友在本区域复活点归队（就近复活），推进到下一区域
 *      全员倒下 → 区域失败：Team Failed 短暂提示后全队在本区域复活点重来，Boss 编队重置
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

	virtual void SpawnBoss();

	UPROPERTY(EditDefaultsOnly, Category = "Match|Boss")
	TSubclassOf<ACBaseEnemyCharacter> BossClass;

	UPROPERTY(EditDefaultsOnly, Category = "Match|Boss")
	float PerExtraPlayerHealthScale = 0.5f;

	/** 编队血量整体修正：第 2+ 只 Boss 使单只血量 × Mul^N，避免总血量随只数线性翻倍（1 = 不修正） */
	UPROPERTY(EditDefaultsOnly, Category = "Match|Boss", meta = (ClampMin = "0.1"))
	float PerBossHealthScaleMul = 1.0f;

	/** 减员狂暴：编队中某只 Boss 死亡时对存活搭档施加的 GE（空 = 不启用；表现可在 GE 上挂通用 GameplayCue） */
	UPROPERTY(EditDefaultsOnly, Category = "Match|Boss")
	TSubclassOf<UGameplayEffect> PartnerEnrageGE;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match|Region")
	float RegionFailResetDelay = 2.0f;

private:
	struct FCoopRegionInfo
	{
		FVector ArenaCenter = FVector::ZeroVector;
		float ArenaRadius = 900.0f;
		TArray<FBossSpawnInfo> BossSpawns;   // 解析后的 Boss 编队（条目类可空 → 生成时回落 GameMode 的 BossClass）
		FTransform ReviveSpawn = FTransform::Identity;
	};

	/** 单只 Boss 的死亡监听绑定（每只一条；触发即解绑 Handle，条目保留到区域收尾供全灭判定） */
	struct FBossDeadBinding
	{
		TWeakObjectPtr<ACBaseEnemyCharacter> Boss;
		FDelegateHandle Handle;
	};

	void CacheRegions();
	const FCoopRegionInfo* GetCurrentRegion() const;
	void CheckArenaEnter();
	void HandleRegionCleared();
	void ResetCurrentRegion();
	void ReviveDeadPlayersAt(const FTransform& SpawnTransform);
	void DestroyCurrentBoss();
	void HandleBossDeadTagChanged(TWeakObjectPtr<ACBaseEnemyCharacter> BossWeak, const FGameplayTag Tag, int32 NewCount);

	/** 减员狂暴：编队中某只 Boss 死亡时，对除它之外的存活者施加 PartnerEnrageGE */
	void ApplyPartnerEnrage(const ACBaseEnemyCharacter* DeadBoss);

	/** 通关收尾（编队已全灭、监听已各自解绑）：清绑定表/幂等标志/GS 登记，尸体交 CorpseLifeSpan 自灭 */
	void ClearRegionBossRegistry();

	TArray<FCoopRegionInfo> Regions;
	int32 CurrentRegionIndex = 0;

	FTimerHandle ArenaCheckTimerHandle;
	FTimerHandle RegionResetTimerHandle;
	TArray<FBossDeadBinding> BossDeadBindings;

	/** 本区域 Boss 已生成的幂等标志（通关/重置时清零）。不用 GS 登记判幂等——通关后上一区尸体的
	 *  引用可能存活到下次 GC（SetLifeSpan 销毁后 TObjectPtr 仍非空），会误挡下一区域的生成 */
	bool bRegionBossSpawned = false;

	/** 区域重置截止时间（WorldTimeSeconds）；>0 = 倒计时推送中，重置完成/区域通关时清零 */
	double RegionResetEndTime = 0.0;

	/** 把区域重置倒计时推给 GameState（复制 + 全端广播），0.5s 循环器调用 */
	void PushRegionResetCountdown();
};
