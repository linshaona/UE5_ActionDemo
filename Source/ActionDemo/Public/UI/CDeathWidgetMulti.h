// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "UI/CDeathWidgetBase.h"
#include "CDeathWidgetMulti.generated.h"

/**
 * 多人模式死亡界面：进入旁观 + 返回标题
 *
 * 多人模式下不显示复活倒计时（服务器按 RespawnDelay 自动重生）；
 * 旁观功能后续实现：点击进入旁观时回调 BP_OnEnterSpectate，届时在蓝图/C++ 中补充具体逻辑。
 */
UCLASS()
class ACTIONDEMO_API UCDeathWidgetMulti : public UCDeathWidgetBase
{
	GENERATED_BODY()

public:
	/** 进入旁观（当前为挂点，具体逻辑后续实现） */
	UFUNCTION(BlueprintCallable, Category = "DeathUI")
	void EnterSpectate();

protected:
	/** 蓝图事件：点击进入旁观（供后续实现旁观逻辑） */
	UFUNCTION(BlueprintImplementableEvent, Category = "DeathUI", meta = (DisplayName = "On Enter Spectate"))
	void BP_OnEnterSpectate();
};
