// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Network/CGameState.h"
#include "CGameFunctionLibrary.generated.h"

class UAbilitySystemComponent;
class APlayerController;
class ACPlayerCharacter;
class UMotionWarpingComponent;
class ACGameState;

FORCEINLINE APlayerController* ResolveOwningPlayerController(AActor* OwningPlayer)
{
	if (!OwningPlayer)
	{
		return nullptr;
	}

	if (AController* Controller = OwningPlayer->GetInstigatorController())
	{
		return Cast<APlayerController>(Controller);
	}

	if (const APawn* Pawn = Cast<APawn>(OwningPlayer))
	{
		return Cast<APlayerController>(Pawn->GetController());
	}

	return nullptr;
}

/**
 * 游戏功能函数库
 */
// 存储锁定候选目标信息的结构体
struct FTargetCandidate
{
	AActor* Actor;
	float TotalScore; // 以屏幕中心为标准，靠近中心的分数越低，筛选最优目标
	FVector2D ScreenPosition; // 在屏幕的位置

	FTargetCandidate(AActor* InActor, float InScore, FVector2D InScreenPos)
		: Actor(InActor), TotalScore(InScore), ScreenPosition(InScreenPos) {}

	// 重载小于运算符，用于排序
	bool operator<(const FTargetCandidate& Other) const
	{
		return TotalScore < Other.TotalScore;
	}
};

UENUM(BlueprintType)
enum class ECustomDirection : uint8
{
	F_0     UMETA(DisplayName = "Forward (0°)"),
	F_L_45  UMETA(DisplayName = "Forward Left (45°)"),
	F_R_45  UMETA(DisplayName = "Forward Right (45°)"),
	F_L_90  UMETA(DisplayName = "Left (90°)"),
	F_R_90  UMETA(DisplayName = "Right (90°)"),
	B_L_45  UMETA(DisplayName = "Back Left (135°)"),
	B_R_45  UMETA(DisplayName = "Back Right (135°)"),
	B_180   UMETA(DisplayName = "Back (180°)")
};

UCLASS()
class ACTIONDEMO_API UCGameFunctionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	/**
	 * 对局模式查询（角色/UI 层模式分支的统一判据，禁止 GetNetMode）：
	 * 无 ACGameState（异常/旧地图兜底）或 mode==Single → Single；
	 * 其余返回对局模式（由对局 GM 的 ACGameState 承载并复制）
	 */
	UFUNCTION(BlueprintPure, Category = "Utils|Match", meta = (WorldContext = "WorldContextObject"))
	static EMatchMode GetMatchMode(const UObject* WorldContextObject);

	/** 是否联机对局（coop/PvP）：单机与无对局状态返回 false */
	UFUNCTION(BlueprintPure, Category = "Utils|Match", meta = (WorldContext = "WorldContextObject"))
	static bool IsMultiplayerMatch(const UObject* WorldContextObject);

	/**
	 * 获取Actor的中心点
	 * @param Actor 要获取中心点的Actor
	 * @return Actor的中心点
	 */
	UFUNCTION(BlueprintCallable)
	static FVector GetActorCenterPoint(AActor* Actor);

	/**
	 * 联机队伍号：敌人恒为 1；玩家取 PlayerState 的 TeamId（协作全员 0，PvP 0/1）；无法判定返回 -1
	 */
	static int32 GetActorTeamId(const AActor* Actor);

	/**
	 * 伤害与 AI 选敌共用的阵营判定。所有模式下敌方角色之间不可互伤。
	 * 单机/无对局状态 → 放行其余阵营组合；
	 * 协作模式 → 玩家不伤玩家（同队免疫），敌人与玩家互相可伤；
	 * PvP → 仅跨队（不同 TeamId）可伤
	 * @return false 时伤害链路应整体跳过（不掉血、不受击、不触发命中反馈）
	 */
	static bool CanDamage(const AActor* Source, const AActor* Target);

	//UFUNCTION(BlueprintCallable)
	static TArray<FTargetCandidate> GetValidTargetCandidates(AActor* OwningPlayer, float SearchRadius);

	UFUNCTION(BlueprintPure, Category = "Utils|Direction")
	static ECustomDirection GetDirection(const float& AngleDeg);

	/**
	 * 根据目标前向和来源向量计算 4 方向枚举
	 * @param TargetForward 目标当前朝向向量 (如 ActorForwardVector)
	 * @param ToInstigator 指向来源/施法者/世界移动方向的向量 (如 MoveDirection, Velocity)
	 * @return 计算出的 4 方向枚举 (ECustomDirection)
	 */
	UFUNCTION(BlueprintPure, Category = "Utils|Direction")
	static ECustomDirection GetHitDirection(const FVector& TargetForward, const FVector& ToInstigator);

	/**
	 * 直接根据 Enhanced Input 的 2D 移动输入向量计算 8 方向枚举
	 * @param MoveInput 2D输入向量 (X: 右+1/左-1, Y: 前+1/后-1)
	 * @return 计算出的 8 方向枚举 (ECustomDirection)
	 */
	UFUNCTION(BlueprintPure, Category = "Utils|Direction")
	static ECustomDirection GetDirectionFromInput2D(const FVector2D& MoveInput);

	/**
	 * 获取方向枚举对应的 FName 名称 (如 "F_0", "F_L_45", "B_180" 等)
	 * @param HitDirection 方向枚举
	 * @return 对应的 FName 名称
	 */
	UFUNCTION(BlueprintPure, Category = "Utils|Direction")
	static FName GetDirectionName(const ECustomDirection& HitDirection);

	/**
	 * 根据角色当前的“加速度方向”，计算这个加速度相对于角色当前朝向的水平角度
	 * @param Character
	 * @return 角度
	 */
	UFUNCTION(BlueprintPure, Category = "Utils|Variables")
	static float GetForwardDirection(const ACharacter* Character);

	UFUNCTION(BlueprintPure, Category = "Utils|Variables")
	static FVector GetForwardDirectionVector(const ACharacter* Character);

	UFUNCTION(BlueprintCallable, Category = "Utils|GAS")
	static void SetAttackMode(UAbilitySystemComponent* ASC, int32 NewMode);

	UFUNCTION()
	static FRotator GetTargetRotate(AActor* Owner);

	/**
	 * 动态计算并更新战斗 Motion Warping 目标（锁定吸附与朝向对齐）
	 * @param Character 玩家角色
	 * @param WarpTargetName 蒙太奇中配置的平移+旋转 Warp Target 名称 (默认为 "CombatTarget")
	 * @param MaxWarpDistance 最大允许吸附圈（在此距离内吸附至身前，超出则移除目标保持原生 Root Motion）
	 * @param TargetOffsetDistance 停在敌人身前的偏移距离 (防止贴脸穿模)
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|MotionWarping")
	static void UpdateCombatMotionWarpTarget(
		ACPlayerCharacter* Character,
		FName WarpTargetName = FName("CombatTarget"),
		float MaxWarpDistance = 600.0f,
		float TargetOffsetDistance = 100.0f
	);

	/** 处理锁定状态下的 Motion Warping 目标计算 */
	static void HandleLockedWarpTarget(
		ACPlayerCharacter* Character,
		UMotionWarpingComponent* MWComp,
		AActor* LockedActor,
		FName WarpTargetName,
		float MaxWarpDistance,
		float TargetOffsetDistance
	);

	/** 处理未锁定状态下的 Motion Warping 目标计算 */
	static void HandleUnlockedWarpTarget(
		ACPlayerCharacter* Character,
		UMotionWarpingComponent* MWComp,
		FName WarpTargetName
	);

	/**
	 * 战斗吸附参数快照（运行时真值，供调试可视化读取）
	 * 来源 = 当前角色身上**激活中**的攻击 GA（普攻/蓄力重击/剑气连段）各自配置的
	 * MaxWarpDistance / WarpTargetOffsetDistance，避免调试器自存一份参数导致画面与手感不符。
	 */
	struct FCombatWarpParams
	{
		/** 是否解析到了攻击 GA（false = 角色身上没有任何攻击技能类可参考，只能用兜底值画图） */
		bool bResolvedFromAbility = false;

		/** 解析来源是否为「此刻正在释放的攻击 GA」；false 但 bResolvedFromAbility=true 时来自技能表配置（站立预览） */
		bool bFromActiveAbility = false;

		/** 参数来源 GA 的类名（调试显示用，未解析到时为 "None"） */
		FString SourceName = TEXT("None");

		/** 攻击 GA 总开关（未解析到时为 false） */
		bool bWarpingEnabled = false;

		/** 蒙太奇中配置的 Warp Target 名 */
		FName WarpTargetName = NAME_None;

		/** 最大有效吸附距离 */
		float MaxWarpDistance = 0.0f;

		/** 身前停顿偏移距离 */
		float TargetOffsetDistance = 0.0f;
	};

	/**
	 * 读取角色攻击技能的吸附参数（调试可视化的唯一数据源）
	 * 优先取「当前激活中」的攻击 GA；没有技能在放时回退到技能表里学到的攻击 GA 配置（便于站立调参预览）
	 * @param Character 目标角色（玩家或任意持有 ASC 的 Actor）
	 */
	static FCombatWarpParams ResolveCombatWarpParams(AActor* Character);
};
