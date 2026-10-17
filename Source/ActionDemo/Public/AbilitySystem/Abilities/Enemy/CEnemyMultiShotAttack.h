// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/Enemy/CEnemyRangedAttack.h"
#include "CEnemyMultiShotAttack.generated.h"

/**
 * 敌人多发远程攻击 (UCEnemyRangedAttack 的批量特化子类)
 *
 * 基类每个生成事件恒定 1 发且不携带数量逻辑；"一次 N 发"的多发形态由本类承担：
 * - 直出通知路径：GetRemoteSpawnCount 覆盖为区间随机，UCSpawnRemoteDamageNotify 每次触发
 *   按本值批量生成（数量优先级不变：GA 实时覆盖 > 通知静态 SpawnCount > 1）；
 * - 直接生成路径（无蒙太奇白盒测试 / UCSpawnProjectileNotify 事件）：OnSpawnProjectile 覆盖为
 *   以 SpawnFanHalfAngle 等角扇形一次生成 N 发（与通知的扇形语义一致，N==1 不偏转）。
 * 战况升级（如血量阶段 3→5）在 GA 蓝图重写 GetRemoteSpawnCount 事件实现。
 */
UCLASS()
class ACTIONDEMO_API UCEnemyMultiShotAttack : public UCEnemyRangedAttack
{
	GENERATED_BODY()

public:
	/** 一次生成数量下限（每次触发在区间内随机抽取；覆盖通知静态 SpawnCount） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Spawn", meta = (ClampMin = "1", ClampMax = "8"))
	int32 SpawnCountMin = 2;

	/** 一次生成数量上限（低于下限时按下限处理） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Spawn", meta = (ClampMin = "1", ClampMax = "8"))
	int32 SpawnCountMax = 2;

	/** 多发扇形总张角的一半（度）；N 发在 ±Half 内等角分布（直接生成路径用，N==1 不偏转） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Spawn", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float SpawnFanHalfAngle = 15.0f;

	virtual int32 GetRemoteSpawnCount_Implementation() const override;
	virtual void OnSpawnProjectile_Implementation(const FGameplayEventData& Payload) override;
};
