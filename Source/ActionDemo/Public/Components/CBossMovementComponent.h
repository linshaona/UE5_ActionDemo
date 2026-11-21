// make by linshao

#pragma once

#include "GameFramework/CharacterMovementComponent.h"
#include "CBossMovementComponent.generated.h"

UCLASS()
class ACTIONDEMO_API UCBossMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

protected:
	virtual void SimulatedTick(float DeltaSeconds) override;
};
