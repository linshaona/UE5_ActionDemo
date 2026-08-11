// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "InputActionValue.h"
#include "GameFramework/PlayerController.h"
#include "CPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
/**
 * 
 */
UCLASS()
class ACTIONDEMO_API ACPlayerController : public APlayerController
{
	GENERATED_BODY()
	
private:
	UPROPERTY(EditAnywhere,Category = "Input")
	TArray<TObjectPtr<UInputMappingContext>>InputMappingContexts;
 

protected:
	void SetupInputComponent() override;

};
