// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Damage/CDamageTypes.h"
#include "IRemoteDamageProvider.generated.h"

/**
 * 远程伤害参数提供者接口 (Remote Damage Params Provider)
 *
 * 生成路径分工（Area2 起的直出链路约定）：
 * - 蒙太奇通知（UCSpawnRemoteDamageNotify 直出模式）只负责"这一帧生成哪个类"；
 * - 伤害参数由"当前激活的攻击 GA"经本接口供给——通知反查施放者 ASC 的激活技能表，
 *   找到实现者后取走 FCDamageEffectParams 注入生成的 Actor；
 * - 查不到 Provider（演出蒙太奇无 GA / 非攻击场景）时，弹体走自身 BP 资产默认值自举。
 *
 * 实现方：配置了完整伤害参数的攻击 GA（UCEnemyRangedAttack 等）。
 * 敌人攻击 GA 被 Attacking 状态锁串行化，同一时刻只有一个攻击 GA 激活，反查不会拿错。
 */
UINTERFACE(MinimalAPI, Blueprintable)
class URemoteDamageProvider : public UInterface
{
	GENERATED_BODY()
};

class ACTIONDEMO_API IRemoteDamageProvider
{
	GENERATED_BODY()

public:
	/** 返回本 GA 配置的完整伤害参数包（SourceActor 应填 GA 的 Avatar） */
	virtual FCDamageEffectParams GetRemoteDamageParams() const { return FCDamageEffectParams(); }

	/**
	 * 本帧生成数量覆盖（通知每次触发实时询问——运行中可动态变化，如血量阶段 3→5）：
	 * 返回 >=1 生效，优先于通知实例的静态 SpawnCount；<1 = 不覆盖，用通知配置。
	 * 默认 -1；GA 蓝图可重写本事件做阶段/狂暴/随机区间等任意动态逻辑。
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "RemoteDamage|Spawn")
	int32 GetRemoteSpawnCount() const;
	virtual int32 GetRemoteSpawnCount_Implementation() const { return -1; }

	/**
	 * 本帧瞄准点覆盖（可选）：返回 true 时，弹体初向 = (瞄准点 - 生成点)，
	 * 覆盖插座/角色朝向的历史解析；false = 不覆盖（历史行为）。
	 * 典型实现：GA 从施放者 AI 黑板的 Vector 键读 BT 预写的瞄准位置（生成帧实时求值）。
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "RemoteDamage|Spawn")
	bool GetRemoteAimLocation(FVector& OutAimLocation) const;
	virtual bool GetRemoteAimLocation_Implementation(FVector& OutAimLocation) const { return false; }
};
