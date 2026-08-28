// Fill out your copyright notice in the Description page of Project Settings.


#include "ActionDemo/Public/Player/CPlayerController.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "GameFramework/Character.h"
#include "Network/CGameState.h"
#include "UI/CMatchOverlayWidget.h"
#include "Blueprint/UserWidget.h"


class UEnhancedInputLocalPlayerSubsystem;

void ACPlayerController::BeginPlay()
{
	Super::BeginPlay();

	TryEnsureMatchOverlay();
}

void ACPlayerController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 客户端进图时 ACGameState 可能尚未复制到位，持续尝试直到对局 HUD 创建完成
	TryEnsureMatchOverlay();
}

void ACPlayerController::TryEnsureMatchOverlay()
{
	if (IsValid(MatchOverlayWidget) || !IsLocalController())
	{
		return;
	}

	const ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr;

	// 仅联机对局创建（单机 BP_Gamemode 下无 ACGameState）；退出联机回单机时 HUD 随 PlayerController 生命周期结束
	if (!MatchGS || MatchGS->GetMatchMode() == EMatchMode::Single)
	{
		return;
	}

	MatchOverlayWidget = CreateWidget<UCMatchOverlayWidget>(this, UCMatchOverlayWidget::StaticClass());
	if (MatchOverlayWidget)
	{
		MatchOverlayWidget->AddToViewport(10);
	}
}

void ACPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	
	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	

	if (IsValid(InputSubsystem))
	{
		for (UInputMappingContext* Context:InputMappingContexts)
		{
			InputSubsystem->AddMappingContext(Context,0);
		}
	}
	
	UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(InputComponent);
	if (!IsValid(EnhancedInputComponent)) return;

	
}

