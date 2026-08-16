// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CBaseCharacter.generated.h"

UCLASS()
class ACTIONDEMO_API ACBaseCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	//ACBaseCharacter();

	ACBaseCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	
	


public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	
	
protected:
	UPROPERTY(ReplicatedUsing = OnRep_Alive)
	bool bAlive{false};
	
public:
	bool GetAlive() const {return bAlive;} ;
	void SetAlive(const bool&Value){bAlive=Value;}
	
//NetWork relate
protected:
	
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;	
	
	UFUNCTION()
	void OnRep_Alive();
};
