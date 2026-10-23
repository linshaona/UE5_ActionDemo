// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "GameplayTagContainer.h"
#include "CSpawnRemoteDamageNotify.generated.h"

class ACRemoteDamageActor;

/**
 * 通用远程伤害实体生成通知 (Generic Remote Damage Actor Spawn Notify)
 *
 * 放置在任意攻击蒙太奇的生成关键帧，帧到达时按 SpawnCount 生成 1..N 个 ACRemoteDamageActor 派生弹体
 * （默认 1，与历史单发行为一致；批量仅直出模式生效）。
 * 双模式（默认直出）：
 * 1. 【直出模式（默认）】：仅权威端 Spawn 由 SpawnClass 指定的弹体类；生成后反查施放者
 *    ASC 当前激活的攻击 GA（IRemoteDamageProvider），取其配置的 FCDamageEffectParams 注入；
 *    查不到 Provider 时弹体走自身 BP 资产默认值自举（SourceActor=Instigator）。
 *    蒙太奇每一帧的通知实例各自配置 SpawnClass——帧级动态选择生成物；
 *    通知实例独立序列化，仅个别帧调高 SpawnCount 即可"只给某个招式"开批量，其余蒙太奇零影响。
 * 2. 【GAS 事件模式（bUseGASInstead）】：只发送 EventTag 给 ASC，由监听的 GA 自行生成
 *    （运行时动态参数场景，如玩家蓄力倍率——存量 UCWaveAttack 链路）。
 * 3. 【调试可视化】：触发生成点绘制盒形线框与朝向箭头。
 *
 * 与存量三个专用通知（SpawnProjectile/SpawnSwordWave/SpawnShockwave）的关系：
 * 存量通知为 GAS 事件优先 + 直出兜底的旧流程，类路径被既有蒙太奇资产引用，保持不动；
 * 新增远程形态（Area2 起的弹幕/爆炸弹等）一律使用本通用类。
 */
UCLASS(meta = (DisplayName = "Spawn Remote Damage Actor"))
class ACTIONDEMO_API UCSpawnRemoteDamageNotify : public UAnimNotify
{
	GENERATED_BODY()

public:
	UCSpawnRemoteDamageNotify();

	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

public:
	// -------------------------------------------------------------
	// 生成配置（直出模式）
	// -------------------------------------------------------------
	/** 生成的远程伤害 Actor 类（ACRemoteDamageActor 派生：弹体/爆炸弹等） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|Spawn")
	TSubclassOf<ACRemoteDamageActor> SpawnClass = nullptr;

	/** 生成插槽名（NAME_None 直接走偏移兜底） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|Spawn")
	FName SpawnSocketName = NAME_None;

	/** 方向来源开关（仅配了 SpawnSocketName 时生效）：
	 *  false（默认，历史行为）= 生成朝向取插座世界旋转——插座挂动画骨骼（头/手）时，
	 *  播放中姿势随骨骼运动，触发帧朝向不可静态预期（编辑器 T-pose 调好 PIE 里也歪）；
	 *  true = 插座只定位置，朝向取角色 ActorRotation（水平稳定向前）——
	 *  "从手/头部位发出、沿角色朝向推进"的经典语义（同 UCEnemyRangedAttack 旧实现） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|Spawn")
	bool bUseActorForward = false;

	/** 生成偏移（X前/Y右/Z上；插槽不存在/未配置时生效） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|Spawn")
	FVector SpawnOffset = FVector(60.0f, 0.0f, 50.0f);

	/** 直出后反查激活 GA（IRemoteDamageProvider）注入伤害参数；false=完全走弹体 BP 默认值 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|Spawn")
	bool bQueryActiveGAParams = true;

	/** 一次生成的数量（默认 1=单发，历史行为不变；>1 批量生成，仅直出模式生效）；
	 *  GA 实现 IRemoteDamageProvider::GetRemoteSpawnCount 返回 >=1 时实时覆盖本值（每次触发动态求值） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|Spawn",
		meta = (ClampMin = "1", ClampMax = "8"))
	int32 SpawnCount = 1;

	/** 批量扇形半张角 (度)：N>1 时第 i 发初向绕 Z 轴在 ±HalfAngle 内等角张开——
	 *  各发等待点随之排成弧线悬停阵，避免同点生成叠成一坨 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|Spawn",
		meta = (ClampMin = "0.0", ClampMax = "180.0", EditCondition = "SpawnCount > 1", EditConditionHides))
	float SpawnFanHalfAngle = 30.0f;

	// -------------------------------------------------------------
	// GAS 事件模式（动态参数场景）
	// -------------------------------------------------------------
	/** true=不直出，只发 EventTag 给 ASC 由监听 GA 生成（玩家蓄力等动态参数链路） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|GAS")
	bool bUseGASInstead = false;

	/** GAS 模式发送的事件 Tag (默认 CTags.Event.Combat.SpawnProjectile) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|GAS")
	FGameplayTag EventTag;

	// -------------------------------------------------------------
	// 调试可视化 (Debug Visualizer)
	// -------------------------------------------------------------
	/** 是否在触发生成点绘制盒形调试线框与朝向箭头 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|Debug")
	bool bDrawDebug = true;

	/** 调试盒半尺寸 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|Debug", meta = (EditCondition = "bDrawDebug"))
	FVector DebugBoxExtent = FVector(20.0f, 20.0f, 20.0f);

	/** 调试线框颜色 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|Debug", meta = (EditCondition = "bDrawDebug"))
	FColor DebugColor = FColor(255, 215, 0, 255); // 金色 (Gold)

	/** 调试线框显示持续时间 (秒) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|Debug", meta = (EditCondition = "bDrawDebug"))
	float DebugDrawDuration = 1.5f;

	/** 调试线框厚度 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|Debug", meta = (EditCondition = "bDrawDebug"))
	float DebugLineThickness = 2.0f;
};
