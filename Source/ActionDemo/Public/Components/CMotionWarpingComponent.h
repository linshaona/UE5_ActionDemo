// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "MotionWarpingComponent.h"

#include "CMotionWarpingComponent.generated.h"


UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UCMotionWarpingComponent : public UMotionWarpingComponent
{
	GENERATED_BODY()

public:
	// Sets default values for this component's properties
	UCMotionWarpingComponent(const FObjectInitializer& ObjectInitializer);

protected:
	// Called when the game starts
	virtual void BeginPlay() override;

public:
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;
};
