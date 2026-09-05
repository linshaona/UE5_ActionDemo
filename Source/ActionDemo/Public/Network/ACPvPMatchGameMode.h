// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Network/CMatchGameMode.h"
#include "ACPvPMatchGameMode.generated.h"

/**
 * PvP 1v1 对局
 *  - 最多 2 人，按加入顺序分队（TeamId 0/1），仅跨队可造成伤害（见 UCGameFunctionLibrary::CanDamage）
 *  - 出生点：地图中标签为 PvP_A / PvP_B 的 PlayerStart（缺省回落引擎默认）
 *  - 满 2 人自动进入倒计时；倒下即入旁观，延迟 PvpVerdictDelay 秒后按存活方判胜负（双方同倒判平局），
 *    有人中途退出则由 Logout 即时判负兜底；无重生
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

	/** 死亡判负延迟（秒）：期间死者自由飞行旁观，倒计时结束按存活方结算 */
	UPROPERTY(EditDefaultsOnly, Category = "Match")
	float PvpVerdictDelay = 3.0f;

private:
	/** 启动判负定时器（全局一个：双方同帧倒地只结算一次） */
	void SchedulePvpVerdict();

	/** 由定时器转发调用：按存活方结算（对局已被中途结算则跳过） */
	void ExecutePvpVerdict();

	FTimerHandle PvpVerdictTimerHandle;
};
