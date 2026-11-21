// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Character/CBaseEnemyCharacter.h"
#include "CBossEnemy.generated.h"

/**
 * Boss 敌人（协作讨伐模式的讨伐目标）
 * 当前阶段为"强化版敌人"骨架：在 BP 中配置更大的体型/血量/招式 GE；
 * 属性缩放（按参战人数提升血量）由 CCoopMatchGameMode 在生成时调用 ApplyPlayerCountScaling。
 * 默认免疫击飞（BeginPlay 各端本地挂 KnockupImmune loose tag，伤害库击飞分支据此拦截）。
 * 后续可扩展：专属技能组、阶段切换（按血量阈值派发 GameplayEvent）等。
 */
UCLASS()
class ACTIONDEMO_API ACBossEnemy : public ACBaseEnemyCharacter
{
	GENERATED_BODY()

public:
	ACBossEnemy(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/**
	 * 按参战玩家数缩放 Boss 属性（服务端调用，在目标 InitializeAttributes 之后执行）
	 * 最终血量 = 当前基础 × (1 + (N-1) × PerExtraPlayerHealthScale) × TotalHealthMul，并把当前血量回满
	 * TotalHealthMul：多 Boss 编队整体修正（第 2+ 只把单只血量乘 Mul，总血量不随只数线性翻倍），默认 1 = 不修正
	 */
	static void ApplyPlayerCountScaling(ACBaseEnemyCharacter* Boss, int32 NumPlayers, float PerExtraPlayerHealthScale, float TotalHealthMul = 1.0f);

protected:
	virtual void BeginPlay() override;
};
