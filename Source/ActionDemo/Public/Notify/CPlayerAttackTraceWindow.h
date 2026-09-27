// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Notify/CBaseAttackTraceWindow.h"
#include "CPlayerAttackTraceWindow.generated.h"

/**
 * 玩家攻击扫掠 ANS：与基类的唯一区别是构造默认勾选 bUseWeaponSockets
 * （从挂在角色身上的武器 Actor 解析插槽——玩家持械攻击的原行为）。
 * 蓝图中可随时取消勾选回退到网格本体插槽路径，所有配置均在基类上。
 */
UCLASS(meta = (DisplayName = "Player Attack Trace Window"))
class ACTIONDEMO_API UCPlayerAttackTraceWindow : public UCBaseAttackTraceWindow
{
	GENERATED_BODY()

public:
	UCPlayerAttackTraceWindow();
};
