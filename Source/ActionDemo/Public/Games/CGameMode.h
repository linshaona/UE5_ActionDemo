// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CGameMode.generated.h"

class APlayerController;

/**
 * 单机模式基类（BP_Gamemode）：ACGameMode + 角色层 = single 的完整玩法。
 *
 * 联机对局（ACMatchGameMode → coop/PvP）在本类之上做"扩展"而非平行分支：
 * - 死亡/复活策略以虚函数默认值挂在基类：GetRespawnCountdown / RequestPlayerRespawn。
 *   单机默认 = SingleRespawnDelay 倒计时后回出生点复活；联机对局在 ACMatchGameMode 覆盖为
 *   "由对局逻辑接管"（coop=全倒区域重置/检查点复活，PvP=延迟判定），死亡 UI 与角色层不持任何策略。
 * - 角色/UI 层禁止 GetNetMode 判据：统一走 UCGameFunctionLibrary::GetMatchMode
 *   （无 ACGameState 或 Single = 单机；其余 = 联机对局）。
 * - 区域/Boss 编队/狂暴等 coop 玩法全部在 ACCoopMatchGameMode，不回灌本类。
 */
UCLASS()
class ACTIONDEMO_API ACGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;

	/** 死亡 UI 的复活倒计时取值（策略在 GameMode，角色只广播）：基类默认 = 单机复活倒计时；联机对局覆盖为 0 */
	virtual float GetRespawnCountdown(const APlayerController* ForPC) const;

	/** 复活请求（死亡 UI 触发）：基类默认 = 单机复活（回出生点）；联机对局覆盖拒绝——复活由对局逻辑负责 */
	virtual bool RequestPlayerRespawn(APlayerController* ForPC);

protected:
	/** 单机复活倒计时秒数（联机对局不使用；BP_Gamemode 可配） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Single")
	float SingleRespawnDelay{5.0f};
};
