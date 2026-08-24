// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Character/CBaseEnemyCharacter.h"
#include "CNormalEnemy.generated.h"

UCLASS()
class ACTIONDEMO_API ACNormalEnemy : public ACBaseEnemyCharacter
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	ACNormalEnemy();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

};
