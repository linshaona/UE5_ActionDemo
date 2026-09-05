// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "InputActionValue.h"
#include "GameFramework/PlayerController.h"
#include "CPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class UCMatchOverlayWidget;
class ASpectatorPawn;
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

	/** 联机对局的旁观者 Pawn 类（在 BP_PlayerController 中配置为 BP_SpectatorPawn；未配置时 GameMode 保持 C++ 兜底类，缺 IA 配置会导致旁观无法移动/转视角） */
	UPROPERTY(EditDefaultsOnly, Category = "Spectating")
	TSubclassOf<ASpectatorPawn> SpectatorPawnClass;

	/** 本地配置了 BP 旁观类时同步给对局 GameMode 的 SpectatorClass（C++ GameMode 不指定资产路径，统一走蓝图配置） */
	void ApplySpectatorPawnClass();
};
