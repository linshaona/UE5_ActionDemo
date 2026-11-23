// make by linshao

#pragma once

#include "CoreMinimal.h"

/**
 * 敌人 AI 黑板键名常量（唯一权威）：BB 资产（BB_NormalEnemy / BB_Boris 等）照此建键，
 * C++ 侧一律引用本头文件，禁止裸字符串——改键名 = 改这里 + 改资产两处
 */
namespace CBTBlackboardKeys
{
	/** Object：自己（感知/控制器写入） */
	constexpr const TCHAR* SelfActor = TEXT("SelfActor");

	/** Object：当前目标（感知写入，追击/攻击分支读） */
	constexpr const TCHAR* Enemy = TEXT("Enemy");

		/** Object：Boss 当前战斗目标（UpdateKeyInfo 写入） */
		constexpr const TCHAR* TargetActor = TEXT("TargetActor");

	/** Vector：巡逻随机落点（UCBTService_RandomLocation 写入，MoveTo 绑定） */
	constexpr const TCHAR* Location = TEXT("Location");

	/** Bool：越界标记（UCBTService_PatrolLeashMonitor 独占写入，回家/追击分流用） */
	constexpr const TCHAR* OutOfPatrolBounds = TEXT("OutOfRange");

	/** Vector：巡逻锚点（区域包围盒中心或出生点；回家分支 MoveTo 绑定） */
	constexpr const TCHAR* PatrolAnchor = TEXT("PatrolAnchor");

	/** Vector：走位落点（后撤/直线横移共用；CBTService_FindBackwardPos / CBTTask_FindLinearStrafePos 写入，
	 *  走位分支 MoveTo 绑定。勿用巡逻 Location 键复用——语义不同） */
	constexpr const TCHAR* MoveToPos = TEXT("MoveToPos");

		/** Bool：Boss 对峙状态标记（true=对峙横移中；CBTTask_SetBlackboardBool 写入，CBTService_StandoffExit 超时/贴身清零） */
		constexpr const TCHAR* IsStandoff = TEXT("IsStandoff");

		/** Float：Boss 自身当前血量百分比（0.0 ~ 1.0，UpdateKeyInfo 写入，血量阶段切换/招式门控用） */
		constexpr const TCHAR* HealthPercent = TEXT("HealthPercent");

		/** Vector：突进锁点快照（CBTService_DashLockLocation 写入/清零，UCEnemyDashAttack 开关开启时读——
		 *  一次决策的多段突进冲同一点，不逐段重瞄；零向量=无锁，GA 回退最近玩家解析） */
		constexpr const TCHAR* DashLockLocation = TEXT("DashLockLocation");
	}
