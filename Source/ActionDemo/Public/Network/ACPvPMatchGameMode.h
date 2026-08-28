// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Network/CMatchGameMode.h"
#include "ACPvPMatchGameMode.generated.h"

/**
 * PvP 1v1 对局
 *  - 最多 2 人，按加入顺序分队（TeamId 0/1），仅跨队可造成伤害（见 UCGameFunctionLibrary::CanDamage）
 *  - 出生点：地图中标签为 PvP_A / PvP_B 的 PlayerStart（缺省回落引擎默认）
 *  - 满 2 人自动进入倒计时；一方倒下（或退出）即判另一方获胜，无重生
 */
UCLASS()
class ACTIONDEMO_API ACPvPMatchGameMode : public ACMatchGameMode
{
	GENERATED_BODY()

public:
	ACPvPMatchGameMode();

protected:
	virtual EMatchMode GetMatchMode() const override { return EMatchMode::PvP; }
	virtual int32 GetMatchMaxPlayers() const override { return 2; }
	virtual FName GetSpawnPointTagForTeam(int32 TeamId) const override;
	virtual void HandlePlayerDeath(ACPlayerState* DeadPlayer) override;
};
