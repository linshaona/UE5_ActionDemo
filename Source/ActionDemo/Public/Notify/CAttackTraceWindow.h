// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "GameplayTagContainer.h"
#include "Utils/UCustomDefinition.h"
#include "CAttackTraceWindow.generated.h"

class UCCombatComponent;

/**
 * 武器刀刃轨迹扫掠攻击检测 ANS
 * 纯配置与时间轴触发器，运行时状态交由角色的 UCCombatComponent 独立维护
 */
UCLASS(meta = (DisplayName = "Attack Trace Window"))
class ACTIONDEMO_API UCAttackTraceWindow : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	UCAttackTraceWindow();

	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;

protected:
	// -------------------------------------------------------------
	// 武器配置
	// -------------------------------------------------------------
	/** 手动指定的目标武器蓝图/Actor类型（如 BP_Weapon，挂载在角色身上） */
	UPROPERTY(EditAnywhere, Category = "AttackTrace|Weapon")
	TSubclassOf<AActor> WeaponClass;

	// -------------------------------------------------------------
	// 轨迹采样与碰撞参数配置
	// -------------------------------------------------------------
	/** 武器自身的起点 Socket 名字（如 Start 或 Weapon_Start） */
	UPROPERTY(EditAnywhere, Category = "AttackTrace|Trace")
	FName SocketStart = FName("Start");

	/** 武器自身的终点 Socket 名字（如 End 或 Weapon_End） */
	UPROPERTY(EditAnywhere, Category = "AttackTrace|Trace")
	FName SocketEnd = FName("End");

	/** 沿刀身均匀分布的采样点数量（默认 5 个，大剑/长柄可增加） */
	UPROPERTY(EditAnywhere, Category = "AttackTrace|Trace", meta = (ClampMin = "2", ClampMax = "16"))
	int32 SampleCount = 5;

	/** 扫掠球体半径（厘米） */
	UPROPERTY(EditAnywhere, Category = "AttackTrace|Trace", meta = (ClampMin = "1.0"))
	float TraceRadius = 15.0f;

	/** 检测碰撞通道（如 ECC_Pawn 或自定义通道） */
	UPROPERTY(EditAnywhere, Category = "AttackTrace|Trace")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Enemy;

	/** 命中时发送给 GAS 的 Event Tag（默认 CTags::Event::Combat::Hit） */
	UPROPERTY(EditAnywhere, Category = "AttackTrace|GAS")
	FGameplayTag HitEventTag;

	/** 是否绘制调试线（用于调整打击判定范围） */
	UPROPERTY(EditAnywhere, Category = "AttackTrace|Debug")
	bool bDrawDebug = true;

	/** 调试线保留时长（秒） */
	UPROPERTY(EditAnywhere, Category = "AttackTrace|Debug", meta = (EditCondition = "bDrawDebug"))
	float DebugDrawDuration = 1.0f;

private:
	/** 计算当前帧沿刀刃分布的所有采样点 */
	void CalculateCurrentSamplePoints(USkeletalMeshComponent* MeshComp, UCCombatComponent* CombatComp, TArray<FVector>& OutPoints) const;

	/** 辅助定位目标武器并获取起点与终点的世界坐标 */
	bool ResolveWeaponSockets(USkeletalMeshComponent* MeshComp, UCCombatComponent* CombatComp, FVector& OutStart, FVector& OutEnd) const;

	/** 检查给定的组件是否匹配当前配置的 Start 与 End 插槽 */
	bool TryGetSocketsFromComponent(const USceneComponent* Comp, FVector& OutStart, FVector& OutEnd) const;

	/** 辅助执行扫掠 */
	void PerformTrace(USkeletalMeshComponent* MeshComp, UCCombatComponent* CombatComp);
};
