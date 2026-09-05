// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Network/CMatchGameMode.h"
#include "ACCoopMatchGameMode.generated.h"

class ACBaseEnemyCharacter;
class ACBossEnemy;

/**
 * 协作讨伐 Boss 对局（最多 4 人）
 *  - 全员同队（TeamId 0），玩家互伤免疫（见 UCGameFunctionLibrary::CanDamage）
 *  - BeginMatch 倒计时结束在 BossSpawn 标签出生点生成 Boss（缺省回落地图出生点偏移），血量按人数缩放
 *  - 玩家倒下 3 秒重生；全队同时倒地判失败；Boss 死亡判讨伐成功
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
	virtual void StartCombat() override;
	virtual void HandlePlayerDeath(ACPlayerState* DeadPlayer) override;

	/** 生成 Boss（幂等：一局只生成一次），并按参战人数缩放属性 */
	virtual ACBaseEnemyCharacter* SpawnBoss();

	/** Boss 类：必须在蓝图子类的类默认值中配置（如 BP_NormalEnemy 或后续 BP_BossEnemy）；未配置时回落 C++ ACBossEnemy 并打警告 */
	UPROPERTY(EditDefaultsOnly, Category = "Match|Boss")
	TSubclassOf<ACBaseEnemyCharacter> BossClass;

	/** 每多一名玩家，Boss 血量提升的比例（N 人 = 基础 × (1 + (N-1) × 该值)） */
	UPROPERTY(EditDefaultsOnly, Category = "Match|Boss")
	float PerExtraPlayerHealthScale = 0.5f;

private:
	void HandleBossDeadTagChanged(TWeakObjectPtr<ACBaseEnemyCharacter> BossWeak, const FGameplayTag Tag, int32 NewCount);

	FDelegateHandle BossDeadDelegateHandle;
};
