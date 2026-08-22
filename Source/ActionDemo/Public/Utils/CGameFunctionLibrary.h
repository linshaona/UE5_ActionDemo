// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CGameFunctionLibrary.generated.h"

class UAbilitySystemComponent;
class APlayerController;
class ACPlayerCharacter;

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
// Struct to store candidate target info
struct FTargetCandidate
{
	AActor* Actor;
	float TotalScore; // 以屏幕中心为标准，靠近中心的分数越低，筛选最优目标
	FVector2D ScreenPosition; //在屏幕的位置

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
	 * 获取Actor的中心点
	 * @param Actor 要获取中心点的Actor
	 * @return Actor的中心点
	 */
	UFUNCTION(BlueprintCallable)
	static FVector GetActorCenterPoint(AActor* Actor);

	//UFUNCTION(BlueprintCallable)
	static TArray<FTargetCandidate> GetValidTargetCandidates(AActor* OwningPlayer, float SearchRadius);

	UFUNCTION(BlueprintPure, Category = "Utils|Direction")
	static ECustomDirection GetDirection(const float& AngleDeg);
	/**
	 * 根据目标前向和来源向量计算 4 方向枚举
	 * @param TargetForward 目标当前朝向向量 (如 ActorForwardVector)
	 * @param ToInstigator 指向来源/施法者/世界移动方向的向量 (如 MovECustomDirection, Velocity)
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

	UFUNCTION(BlueprintCallable,Category="Utils|GAS")
	static void SetAttackMode(UAbilitySystemComponent* ASC,int32 NewMode);

	UFUNCTION()
	static FRotator GetTargetRotate(AActor* Owner);

	/**
	 * 动态计算并更新战斗 Motion Warping 目标（朝向转向与可选位移吸附）
	 * @param Character 玩家角色
	 * @param WarpTargetName 蒙太奇中配置的 Warp Target 名称 (默认为 "CombatTarget")
	 * @param MaxWarpDistance 锁定目标有效检测距离 (默认 500 单位)
	 * @param TargetOffsetDistance 停在敌人身前的偏移距离 (默认 120 单位，防止贴脸穿模)
	 * @param AttackMontage 当前攻击蒙太奇
	 * @param bEnableTranslationWarp 是否允许位移吸附 (false: 仅原地对齐朝向转向; true: 锁定状态下平滑位移突进到目标身前)
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|MotionWarping")
	static void UpdateCombatMotionWarpTarget(ACPlayerCharacter* Character, FName WarpTargetName = FName("CombatTarget"), float MaxWarpDistance = 500.0f, float TargetOffsetDistance = 120.0f, const UAnimMontage* AttackMontage = nullptr, bool bEnableTranslationWarp = false);
};
