// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "GameplayTagContainer.h"
#include "Utils/UCustomDefinition.h"
#include "CAttackTraceWindow.generated.h"

/**
 * 扫掠检测武器指定方式
 */
UENUM(BlueprintType)
enum class ETraceWeaponSource : uint8
{
	/** 1. 自动检索：自动寻找角色身上挂载的武器 Actor/Mesh，若无则使用角色骨骼 */
	AutoDetect UMETA(DisplayName = "自动检索 (Auto Detect)"),

	/** 2. 按挂接插槽指定：根据武器挂在角色哪个插槽来找（如 hand_rSocket / hand_lSocket / weapon_back） */
	AttachedSocket UMETA(DisplayName = "按角色挂接插槽指定 (By Attached Socket)"),

	/** 3. 按组件标签指定：根据武器/组件的 Component Tag（如 Weapon_Main / Weapon_Sub）精确指定 */
	ComponentTag UMETA(DisplayName = "按组件Tag指定 (By Component Tag)"),

	/** 4. 按武器Class指定：根据挂载的 Actor 类型（如 ACWeapon / BP_GreatSword）指定 */
	WeaponClass UMETA(DisplayName = "按武器类型指定 (By Weapon Class)"),

	/** 5. 角色自身骨骼：直接从角色 SkeletalMesh 上采样 (如拳脚体术) */
	CharacterMesh UMETA(DisplayName = "角色自身骨骼 (Character Mesh)")
};

/**
 * 武器刀刃轨迹扫掠攻击检测 ANS
 * 沿武器长度等间距采样多个点，跨帧执行 Sweep 扫掠，精准还原挥刀扇面并防穿模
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
	// 武器指定与目标过滤配置
	// -------------------------------------------------------------
	/** 如何定位与指定目标武器 */
	UPROPERTY(EditAnywhere, Category = "AttackTrace|Weapon")
	ETraceWeaponSource WeaponSource = ETraceWeaponSource::AutoDetect;

	/**
	 * 当 WeaponSource 为 [AttachedSocket] 时生效：
	 * 武器挂在角色骨骼上的插槽名（例如 hand_rSocket、hand_lSocket）
	 */
	UPROPERTY(EditAnywhere, Category = "AttackTrace|Weapon", meta = (EditCondition = "WeaponSource == ETraceWeaponSource::AttachedSocket", EditConditionHides))
	FName AttachedSocketName = FName("hand_rSocket");

	/**
	 * 当 WeaponSource 为 [ComponentTag] 时生效：
	 * 武器组件上的 Tag 名称（例如 Weapon_Sword、Weapon_Left 等）
	 */
	UPROPERTY(EditAnywhere, Category = "AttackTrace|Weapon", meta = (EditCondition = "WeaponSource == ETraceWeaponSource::ComponentTag", EditConditionHides))
	FName TargetComponentTag = FName("Weapon");

	/**
	 * 当 WeaponSource 为 [WeaponClass] 时生效：
	 * 挂载的目标武器 Actor 类型过滤（例如 ACWeapon 或子类蓝图）
	 */
	UPROPERTY(EditAnywhere, Category = "AttackTrace|Weapon", meta = (EditCondition = "WeaponSource == ETraceWeaponSource::WeaponClass", EditConditionHides))
	TSubclassOf<AActor> TargetWeaponClass;

	// -------------------------------------------------------------
	// 轨迹采样与碰撞参数配置
	// -------------------------------------------------------------
	/** 武器自身的起点 Socket 名字（如护手/刀柄，如 Start 或 Weapon_Start） */
	UPROPERTY(EditAnywhere, Category = "AttackTrace|Trace")
	FName SocketStart = FName("Start");

	/** 武器自身的终点 Socket 名字（如刀尖/剑尖，如 End 或 Weapon_End） */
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
	/** 记录上一帧每个采样点的世界坐标 */
	TArray<FVector> LastFrameSamplePoints;

	/** 本次攻击已经命中的目标列表（去重） */
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> HitActors;

	/** 计算当前帧沿刀刃分布的所有采样点 */
	void CalculateCurrentSamplePoints(USkeletalMeshComponent* MeshComp, TArray<FVector>& OutPoints) const;

	/** 辅助定位目标武器并获取起点与终点的世界坐标 */
	bool ResolveWeaponSockets(USkeletalMeshComponent* MeshComp, FVector& OutStart, FVector& OutEnd) const;

	/** 检查给定的组件是否匹配当前配置的 Start 与 End 插槽 */
	bool TryGetSocketsFromComponent(const USceneComponent* Comp, FVector& OutStart, FVector& OutEnd) const;

	/** 辅助执行扫掠 */
	void PerformTrace(USkeletalMeshComponent* MeshComp);
};
