// make by linshao

#include "Character/CNormalEnemy.h"


// Sets default values
ACNormalEnemy::ACNormalEnemy()
{
	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
}

// Called when the game starts or when spawned
void ACNormalEnemy::BeginPlay()
{
	Super::BeginPlay();
	
}

// Called every frame
void ACNormalEnemy::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}


