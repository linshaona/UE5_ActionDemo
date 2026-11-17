// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "CBasePoiseBreak.h"
#include "CPoiseBreak.generated.h"

/**
 * 玩家破韧倒地 GA（2026-11-17 拆分：通用流程上收至 UCBasePoiseBreak，本类保留原类名承载玩家特化，
 * GA_PoiseBreak 资产引用零迁移）
 *
 * 玩家差异：无——输入层自锁（禁用输入由死亡/硬直等既有机制覆盖），倒地开始/结束钩子留空。
 * 保留独立类是为了后续玩家侧特化（如倒地时长不同、起身受击保护窗口）不用再动敌人侧。
 */
UCLASS()
class ACTIONDEMO_API UCPoiseBreak : public UCBasePoiseBreak
{
	GENERATED_BODY()

public:
	UCPoiseBreak();
};
