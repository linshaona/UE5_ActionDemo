// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CGameFunctionLibrary.generated.h"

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
};
