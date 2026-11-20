// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "UI/CDeathWidgetBase.h"
#include "CDeathWidgetSingle.generated.h"

/**
 * 单人模式死亡界面：复活 + 返回标题
 *
 * 复活按钮在倒计时结束（On Respawn Countdown Finished）前不可点击——
 * 蓝图按 IsRespawnReady / BP_OnRespawnCountdownFinished 控制按钮可用态，C++ 侧再兜底校验。
 */
UCLASS()
class ACTIONDEMO_API UCDeathWidgetSingle : public UCDeathWidgetBase
{
	GENERATED_BODY()

public:
	/** 复活：清除死亡状态并立即重生（仅倒计时结束后有效，仅单人模式） */
	UFUNCTION(BlueprintCallable, Category = "DeathUI")
	void Revive();

protected:
	virtual void HandleDeathStarted(float RespawnCountdown) override;
};
