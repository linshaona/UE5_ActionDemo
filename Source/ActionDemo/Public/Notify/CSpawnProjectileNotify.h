// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "GameplayTagContainer.h"
#include "CSpawnProjectileNotify.generated.h"

class ACProjectile;

/**
 * 投射物生成动画通知 (AnimNotify for Spawning Projectiles)
 *
 * 放置在敌人远程攻击蒙太奇中投掷/射击的关键帧（仿 UCSpawnSwordWaveNotify）：
 * 1. 【默认 GAS 事件模式】：通过角色的 ASC 触发 GameplayEvent (默认 Tag: CTags.Event.Combat.SpawnProjectile)，
 *    由 UCEnemyRangedAttack GA 统一读取投射物配置（伤害、弹道Actor、插槽偏移等）并执行生成。
 * 2. 【独立直出模式 (可选)】：若勾选 bDirectSpawnIfNoGAS 或角色无对应 GA，Notify 也可直接在指定的插槽位置 Spawn 投射物实体。
 * 3. 【调试可视化】：支持在触发生成点绘制带朝向与旋转的球形调试线框。
 */
UCLASS(meta = (DisplayName = "Spawn Projectile"))
class ACTIONDEMO_API UCSpawnProjectileNotify : public UAnimNotify
{
	GENERATED_BODY()

public:
	UCSpawnProjectileNotify();

	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

protected:
	// -------------------------------------------------------------
	// GAS 事件模式配置 (推荐)
	// -------------------------------------------------------------
	/** 发送给角色的 GameplayEvent Tag (默认为 CTags::Event::Combat::SpawnProjectile) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|GAS")
	FGameplayTag EventTag;

	// -------------------------------------------------------------
	// 独立直出模式配置 (当不依赖 GA 或备用时生效)
	// -------------------------------------------------------------
	/** 当角色未激活对应 GA 或无 ASC 时，是否直接由 Notify 在插槽生成投射物 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|DirectSpawn")
	bool bDirectSpawnIfNoGAS = false;

	/** 直出模式下生成的投射物 Actor 类 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|DirectSpawn", meta = (EditCondition = "bDirectSpawnIfNoGAS"))
	TSubclassOf<ACProjectile> DirectProjectileClass = nullptr;

	/** 直出模式下发射投射物的骨骼/武器插槽名称 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|DirectSpawn", meta = (EditCondition = "bDirectSpawnIfNoGAS"))
	FName DirectSpawnSocketName = NAME_None;

	/** 直出模式下投射物相对角色或插槽的世界位置生成偏移 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|DirectSpawn", meta = (EditCondition = "bDirectSpawnIfNoGAS"))
	FVector DirectSpawnOffset = FVector(60.0f, 0.0f, 50.0f);

	/** 直出模式下的基础伤害 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|DirectSpawn", meta = (EditCondition = "bDirectSpawnIfNoGAS"))
	float DirectBaseDamage = 12.0f;

	// -------------------------------------------------------------
	// 调试可视化 (Debug Visualizer)
	// -------------------------------------------------------------
	/** 是否在触发生成时绘制球形调试线框与朝向箭头 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|Debug")
	bool bDrawDebug = true;

	/** 调试球体半径 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|Debug", meta = (EditCondition = "bDrawDebug"))
	float DebugSphereRadius = 15.0f;

	/** 调试球体线框颜色 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|Debug", meta = (EditCondition = "bDrawDebug"))
	FColor DebugSphereColor = FColor(0, 255, 255, 255); // 青色 (Cyan)

	/** 调试线框显示持续时间 (秒) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|Debug", meta = (EditCondition = "bDrawDebug"))
	float DebugDrawDuration = 1.5f;

	/** 调试线框厚度 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile|Debug", meta = (EditCondition = "bDrawDebug"))
	float DebugLineThickness = 2.0f;
};
