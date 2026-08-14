// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CGameFunctionLibrary.generated.h"

/**
 * 游戏功能函数库
 */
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
};
