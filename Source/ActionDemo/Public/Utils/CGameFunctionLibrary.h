// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CGameFunctionLibrary.generated.h"

class UAbilitySystemComponent;
class APlayerController;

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
	 * 根据目标前向和来源向量计算 8 方向枚举 (以 45° 为一个扇区)
	 * @param TargetForward 目标当前朝向向量 (如 ActorForwardVector)
	 * @param ToInstigator 指向来源/施法者/世界移动方向的向量 (如 MovECustomDirection, Velocity)
	 * @return 计算出的 8 方向枚举 (ECustomDirection)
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
};
