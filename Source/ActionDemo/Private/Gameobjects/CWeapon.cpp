// Fill out your copyright notice in the Description page of Project Settings.

#include "Gameobjects/CWeapon.h"

// Sets default values
ACWeapon::ACWeapon()
{
	WeaponRootComp = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponRootComp"));
	SetRootComponent(WeaponRootComp);

	WeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponMesh"));
	WeaponMesh->SetupAttachment(WeaponRootComp);

	// 作为角色的 ChildActorComponent 时由角色驱动，表现由 GameplayCue 全端同步
	bReplicates = false;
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

void ACWeapon::SwitchModeColor_Implementation(const int32 Mode)
{
	if (!WeaponMesh)
	{
		return;
	}

	if (!InterfaceMaterial.IsValidIndex(Mode))
	{
		UE_LOG(LogTemp, Warning, TEXT("[%s] InterfaceMaterial for Mode %d is not assigned or index out of range!"), *GetNameSafe(this), Mode);
		return;
	}

	WeaponMesh->SetMaterial(0, InterfaceMaterial[Mode]);
}
