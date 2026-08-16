// Fill out your copyright notice in the Description page of Project Settings.


#include "ActionDemo/Public/Character/CBaseCharacter.h"

#include "MaterialStatsCommon.h"
#include "Net/UnrealNetwork.h"


/*// Sets default values
ACBaseCharacter::ACBaseCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	
	
}*/

ACBaseCharacter::ACBaseCharacter(const FObjectInitializer& ObjectInitializer): Super(ObjectInitializer)
{
	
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

void ACBaseCharacter::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	
	DOREPLIFETIME(ACBaseCharacter, bAlive);
}

void ACBaseCharacter::OnRep_Alive()
{
	//TO DO 增加死亡表现
}

