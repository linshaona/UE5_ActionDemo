// Fill out your copyright notice in the Description page of Project Settings.


#include "Gameobjects/CWeapon.h"


// Sets default values
ACWeapon::ACWeapon()
{
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	//PrimaryActorTick.bCanEverTick = true;
	
	WeaponRootComp = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponRootComp"));
	SetRootComponent(WeaponRootComp);
	
	WeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponMesh"));
	WeaponMesh->SetupAttachment(WeaponRootComp);
	
	bReplicates = true;
}

// Called when the game starts or when spawned
void ACWeapon::BeginPlay()
{
	Super::BeginPlay();
	
}

// Called every frame
void ACWeapon::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

