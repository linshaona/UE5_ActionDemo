// Fill out your copyright notice in the Description page of Project Settings.


#include "ActionDemo/Public/Character/CBaseCharacter.h"

#include "MaterialStatsCommon.h"


// Sets default values
ACBaseCharacter::ACBaseCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	
	
}


void ACBaseCharacter::BeginPlay()
{
	Super::BeginPlay();
	
}


void ACBaseCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}


void ACBaseCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
}

