// make by linshao

#include "UI/CMultiplayMenuWidget.h"

#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	constexpr int32 CDefaultNetPort = 7777;

	// 跳关/进对局前必须恢复游戏输入模式：NativeConstruct 设置的 InputModeUIOnly 会在 GameViewportClient
	// 上置 bIgnoreInput=true，而 GameViewportClient 跨 OpenLevel/ClientTravel 存活，
	// 不复位则进入对局后完全无法控制
	void RestoreGameInputMode(UUserWidget* Widget)
	{
		if (APlayerController* PC = Widget->GetOwningPlayer())
		{
			FInputModeGameOnly GameMode;
			PC->SetInputMode(GameMode);
			PC->bShowMouseCursor = false;
		}
	}
}

UCMultiplayMenuWidget::UCMultiplayMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

void UCMultiplayMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UCGameInstance* GameInstance = Cast<UCGameInstance>(GetGameInstance()))
	{
		GameInstance->OnJoinRoomResult.AddDynamic(this, &UCMultiplayMenuWidget::HandleJoinRoomResult);
	}

	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(TakeWidget());
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(InputMode);
		PC->bShowMouseCursor = true;
	}
}

void UCMultiplayMenuWidget::NativeDestruct()
{
	if (UCGameInstance* GameInstance = Cast<UCGameInstance>(GetGameInstance()))
	{
		GameInstance->OnJoinRoomResult.RemoveDynamic(this, &UCMultiplayMenuWidget::HandleJoinRoomResult);
	}

	Super::NativeDestruct();
}

void UCMultiplayMenuWidget::HostCoopMatch(const FString& MapPath, int32 Port)
{
	RestoreGameInputMode(this);

	if (UWorld* World = GetWorld())
	{
		const int32 ActualPort = Port > 0 ? Port : CDefaultNetPort;
		const FString Options = FString::Printf(TEXT("?listen?port=%d?game=/Script/ActionDemo.ACCoopMatchGameMode"), ActualPort);
		UGameplayStatics::OpenLevel(World, FName(*MapPath), true, Options);
	}
}

void UCMultiplayMenuWidget::HostPvPMatch(const FString& MapPath, int32 Port)
{
	RestoreGameInputMode(this);

	if (UWorld* World = GetWorld())
	{
		const int32 ActualPort = Port > 0 ? Port : CDefaultNetPort;
		const FString Options = FString::Printf(TEXT("?listen?port=%d?game=/Script/ActionDemo.ACPvPMatchGameMode"), ActualPort);
		UGameplayStatics::OpenLevel(World, FName(*MapPath), true, Options);
	}
}

bool UCMultiplayMenuWidget::JoinMatch(const FString& ServerAddress)
{
	RestoreGameInputMode(this);

	// 发起与结果判定都在 GameInstance（跨地图存活），这里只做转发
	UCGameInstance* GameInstance = Cast<UCGameInstance>(GetGameInstance());
	return GameInstance ? GameInstance->JoinMatch(ServerAddress) : false;
}

void UCMultiplayMenuWidget::HandleJoinRoomResult(bool bSucceeded, const FString& Reason)
{
	OnJoinFinished.Broadcast(bSucceeded, Reason);
}
