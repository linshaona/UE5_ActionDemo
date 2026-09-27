// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "GameplayTagContainer.h"
#include "Utils/UCustomDefinition.h"
#include "CBaseAttackTraceWindow.generated.h"

class UCCombatComponent;

/**
 * 打击段插槽模式（子类蓝图可各自选择）
 */
UENUM(BlueprintType)
enum class EAttackTraceSocketMode : uint8
{
	/** 双插槽：SocketStart→SocketEnd 线段插值出 SampleCount 个采样球（横扫带，原行为） */
	Dual,
	/** 单插槽：仅 SocketStart 一个采样球，沿其运动轨迹扫掠（SampleCount 无效，TraceRadius 即判定范围） */
	Single
};

/**
 * 武器刀刃轨迹扫掠攻击检测 ANS（基类）
 * 纯配置与时间轴触发器，运行时状态交由角色的 UCCombatComponent 独立维护。
 *
 * 打击段采样点的来源由 bUseWeaponSockets 复选框自由选择：
 *  - 不勾选（默认）：读网格本体 (MeshComp) 上的插槽——空手角色（如 Boris 拳脚）或以骨骼
 *    插槽定位打击段的敌人直接使用，填插槽名即可；
 *  - 勾选：从挂在角色身上的武器 Actor 解析（原玩家行为），此时才可配置 WeaponClass。
 *  - 解析失败（插槽不存在/无武器）时本窗口不产生任何判定（静默，不报错）。
 *
 * 插槽模式 SocketMode 由各子类蓝图自由选择：
 *  - Dual：SocketStart→SocketEnd 线段插值采样；
 *  - Single：仅 SocketStart 单球心，沿其运动轨迹扫掠（适合出拳/踢腿的末端轨迹判定）。
 */
UCLASS(meta = (DisplayName = "Attack Trace Window"))
class ACTIONDEMO_API UCBaseAttackTraceWindow : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	UCBaseAttackTraceWindow();

	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;

protected:
	/**
	 * 解析本次扫掠的起点/终点世界坐标（Dual 模式，每帧调用）
	 * 按 bUseWeaponSockets 分流：勾选 → 武器 Actor 上的 SocketStart/SocketEnd；不勾选 → 网格本体插槽
	 */
	virtual bool ResolveAttackSockets(USkeletalMeshComponent* MeshComp, UCCombatComponent* CombatComp, FVector& OutStart, FVector& OutEnd) const;

	/**
	 * 解析单插槽世界坐标（Single 模式，每帧调用）
	 * 按 bUseWeaponSockets 分流：勾选 → 武器 Actor 上的 SocketStart；不勾选 → 网格本体插槽
	 */
	virtual bool ResolveSingleSocket(USkeletalMeshComponent* MeshComp, UCCombatComponent* CombatComp, FVector& OutPoint) const;

	// -------------------------------------------------------------
	// 武器配置（可选项：勾选 bUseWeaponSockets 后才生效/显示）
	// -------------------------------------------------------------
	/** 勾选：从挂在角色身上的武器 Actor 解析打击段插槽；不勾选：使用网格本体插槽（空手/敌人） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AttackTrace|Weapon")
	bool bUseWeaponSockets = false;

	/** 手动指定的目标武器蓝图/Actor类型（如 BP_Weapon，挂载在角色身上；仅勾选 bUseWeaponSockets 时生效） */
	UPROPERTY(EditAnywhere, Category = "AttackTrace|Weapon", meta = (EditCondition = "bUseWeaponSockets", EditConditionHides))
	TSubclassOf<AActor> WeaponClass;

	// -------------------------------------------------------------
	// 轨迹采样与碰撞参数配置
	// -------------------------------------------------------------
	/** 插槽模式：双插槽线段采样 / 单插槽轨迹扫掠（各子类蓝图可自由选择） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AttackTrace|Trace")
	EAttackTraceSocketMode SocketMode = EAttackTraceSocketMode::Dual;

	/** 打击段起点插槽名（网格本体插槽或武器 Actor 插槽，如 Start 或 Weapon_Start / ATK_hand_l） */
	UPROPERTY(EditAnywhere, Category = "AttackTrace|Trace")
	FName SocketStart = FName("Start");

	/** 打击段终点插槽名（仅 Dual 模式使用；网格本体插槽或武器 Actor 插槽，如 End 或 Weapon_End） */
	UPROPERTY(EditAnywhere, Category = "AttackTrace|Trace", meta = (EditCondition = "SocketMode == EAttackTraceSocketMode::Dual", EditConditionHides))
	FName SocketEnd = FName("End");

	/** 沿刀身均匀分布的采样点数量（默认 5 个，大剑/长柄可增加；仅 Dual 模式使用） */
	UPROPERTY(EditAnywhere, Category = "AttackTrace|Trace", meta = (ClampMin = "2", ClampMax = "16", EditCondition = "SocketMode == EAttackTraceSocketMode::Dual", EditConditionHides))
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
	/** 检查给定组件上单个插槽是否存在并取其世界坐标 */
	bool TryGetSocketFromComponent(const USceneComponent* Comp, FName SocketName, FVector& OutPoint) const;

	/** 检查给定的组件是否匹配当前配置的 Start 与 End 插槽 */
	bool TryGetSocketsFromComponent(const USceneComponent* Comp, FVector& OutStart, FVector& OutEnd) const;

	/** 武器路径：从挂在角色身上的武器 Actor 解析插槽组件（bUseWeaponSockets 勾选时使用） */
	USceneComponent* ResolveWeaponSocketComponent(USkeletalMeshComponent* MeshComp, UCCombatComponent* CombatComp, FName InSocketStart, FName InSocketEnd) const;

	/** 计算当前帧沿刀刃分布的所有采样点 */
	void CalculateCurrentSamplePoints(USkeletalMeshComponent* MeshComp, UCCombatComponent* CombatComp, TArray<FVector>& OutPoints) const;

	/** 辅助执行扫掠 */
	void PerformTrace(USkeletalMeshComponent* MeshComp, UCCombatComponent* CombatComp);
};
