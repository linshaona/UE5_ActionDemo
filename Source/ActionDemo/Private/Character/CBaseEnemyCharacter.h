// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Character/CBaseCharacter.h"
#include "CBaseEnemyCharacter.generated.h"

UCLASS()
class ACTIONDEMO_API ACBaseEnemyCharacter : public ACBaseCharacter
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	ACBaseEnemyCharacter();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
};
