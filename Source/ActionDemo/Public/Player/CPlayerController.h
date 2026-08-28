// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "InputActionValue.h"
#include "GameFramework/PlayerController.h"
#include "CPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class UCMatchOverlayWidget;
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

	UPROPERTY()
	TObjectPtr<UCMatchOverlayWidget> MatchOverlayWidget;


protected:
	void BeginPlay() override;
	void Tick(float DeltaTime) override;
	void SetupInputComponent() override;

private:
	/** 联机对局的极简状态 HUD：等 ACGameState 同步就绪后创建一次（仅联机对局，单机不创建） */
	void TryEnsureMatchOverlay();

};
