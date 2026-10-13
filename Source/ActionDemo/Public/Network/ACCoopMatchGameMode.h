// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Network/CMatchGameMode.h"
#include "ACCoopMatchGameMode.generated.h"

class ACBaseEnemyCharacter;
class ACBossEnemy;
class UGameplayEffect;

/**
 * 协作讨伐：完全复用 ACGameMode 的区域/预置敌人/检查点流程，
 * 只补充 Coop 策略——人数血量缩放、编队血量修正、减员狂暴与全灭重置延迟。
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
	virtual float GetRegionResetDelay() const override { return RegionFailResetDelay; }

	virtual void HandleRegionEnemiesClaimed(const TArray<ACBaseEnemyCharacter*>& Enemies, const TArray<ACBossEnemy*>& Bosses) override;
	virtual void HandleRegionEnemyDied(ACBaseEnemyCharacter* DeadEnemy, bool bBoss) override;

	/** 兼容旧资产的动态生成配置：预置敌人流程不再消费；待蓝图重存后可删除 */
	UPROPERTY(EditDefaultsOnly, Category = "Match|Boss")
	TSubclassOf<ACBaseEnemyCharacter> BossClass;

	/** 每名额外玩家给 Boss 增加的血量比例 */
	UPROPERTY(EditDefaultsOnly, Category = "Match|Boss")
	float PerExtraPlayerHealthScale = 0.5f;

	/** 编队血量整体修正：第 2+ 只 Boss 使单只血量 × Mul^N */
	UPROPERTY(EditDefaultsOnly, Category = "Match|Boss", meta = (ClampMin = "0.1"))
	float PerBossHealthScaleMul = 1.0f;

	/** Boss 减员狂暴 GE（空 = 不启用） */
	UPROPERTY(EditDefaultsOnly, Category = "Match|Boss")
	TSubclassOf<UGameplayEffect> PartnerEnrageGE;

	/** 全灭后到区域重载的提示时长 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match|Region")
	float RegionFailResetDelay = 2.0f;

private:
	void ApplyPartnerEnrage(const ACBaseEnemyCharacter* DeadBoss);
};
