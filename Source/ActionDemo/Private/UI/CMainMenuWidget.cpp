// make by linshao

#include "UI/CMainMenuWidget.h"

#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

UCMainMenuWidget::UCMainMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

void UCMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(TakeWidget());
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(InputMode);
		PC->bShowMouseCursor = true;
	}
}

void UCMainMenuWidget::StartSinglePlayer(const FString& MapPath)
{
	// 跳关前必须恢复游戏输入模式：NativeConstruct 设置的 InputModeUIOnly 会在 GameViewportClient
	// 上置 bIgnoreInput=true，而 GameViewportClient 跨 OpenLevel 存活（属于 GameInstance 不随关卡销毁），
	// 新关卡重生的 PlayerController 不会再调用 SetInputMode —— 不复位则进入关卡后完全无法控制
	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeGameOnly GameMode;
		PC->SetInputMode(GameMode);
		PC->bShowMouseCursor = false;
	}

	if (UWorld* World = GetWorld())
	{
		UGameplayStatics::OpenLevel(World, FName(*MapPath), true);
	}
}

void UCMainMenuWidget::QuitGame()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		UKismetSystemLibrary::QuitGame(GetWorld(), PC, EQuitPreference::Quit, false);
	}
}
