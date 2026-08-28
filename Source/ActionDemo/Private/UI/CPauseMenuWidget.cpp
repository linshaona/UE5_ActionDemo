// make by linshao

#include "UI/CPauseMenuWidget.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

UCPauseMenuWidget::UCPauseMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

bool UCPauseMenuWidget::IsMultiplayerSession() const
{
	if (const UWorld* World = GetWorld())
	{
		// 正在作为客户端连接，或者作为监听服务器且连接数大于1
		const ENetMode NetMode = World->GetNetMode();
		return NetMode == NM_Client || NetMode == NM_ListenServer || NetMode == NM_DedicatedServer;
	}
	return false;
}

void UCPauseMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 单人模式下冻结游戏世界；多人联机不能冻结世界
	if (!IsMultiplayerSession())
	{
		UGameplayStatics::SetGamePaused(GetWorld(), true);
	}

	// 捕获输入并显示鼠标
	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeGameAndUI InputMode;
		InputMode.SetWidgetToFocus(TakeWidget());
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(InputMode);
		PC->bShowMouseCursor = true;
	}
}

void UCPauseMenuWidget::NativeDestruct()
{
	// 无论以何种途径销毁界面，都确保恢复世界运行
	if (!IsMultiplayerSession())
	{
		UGameplayStatics::SetGamePaused(GetWorld(), false);
	}

	Super::NativeDestruct();
}

void UCPauseMenuWidget::ResumeGame()
{
	// 解除暂停
	if (!IsMultiplayerSession())
	{
		UGameplayStatics::SetGamePaused(GetWorld(), false);
	}

	// 恢复游戏输入模式并隐藏鼠标光标
	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeGameOnly InputMode;
		PC->SetInputMode(InputMode);
		PC->bShowMouseCursor = false;
	}

	// 从父级移除销毁界面
	RemoveFromParent();
}

void UCPauseMenuWidget::RestartLevel()
{
	// 先解除暂停
	if (!IsMultiplayerSession())
	{
		UGameplayStatics::SetGamePaused(GetWorld(), false);
	}

	if (UWorld* World = GetWorld())
	{
		const FString CurrentLevelName = UGameplayStatics::GetCurrentLevelName(World, true);
		UGameplayStatics::OpenLevel(World, FName(*CurrentLevelName), true);
	}
}

void UCPauseMenuWidget::ReturnToMainMenu(const FString& MainMenuMapPath)
{
	// 先解除暂停
	if (!IsMultiplayerSession())
	{
		UGameplayStatics::SetGamePaused(GetWorld(), false);
	}

	APlayerController* PC = GetOwningPlayer();
	if (!PC)
	{
		PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	}

	if (PC)
	{
		// 客户端断开连接或单人模式统一使用 ClientTravel 加载主菜单地图
		PC->ClientTravel(MainMenuMapPath, TRAVEL_Absolute);
	}
	else if (UWorld* World = GetWorld())
	{
		UGameplayStatics::OpenLevel(World, FName(*MainMenuMapPath), true);
	}
}

void UCPauseMenuWidget::QuitGame()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		UKismetSystemLibrary::QuitGame(GetWorld(), PC, EQuitPreference::Quit, false);
	}
}
