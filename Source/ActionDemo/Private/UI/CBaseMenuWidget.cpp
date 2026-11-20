// make by linshao

#include "UI/CBaseMenuWidget.h"

#include "Utils/CGameFunctionLibrary.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Sound/SoundBase.h"

UCBaseMenuWidget::UCBaseMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

void UCBaseMenuWidget::ApplyUIInputMode()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(TakeWidget());
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(InputMode);
		PC->bShowMouseCursor = true;
	}
}

void UCBaseMenuWidget::ApplyGameAndUIInputMode()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeGameAndUI InputMode;
		InputMode.SetWidgetToFocus(TakeWidget());
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(InputMode);
		PC->bShowMouseCursor = true;
	}
}

void UCBaseMenuWidget::RestoreGameInputMode()
{
	// 跳关/进对局前必须恢复游戏输入模式：InputMode 的 UI 态会在 GameViewportClient 上置
	// bIgnoreInput=true，而 GameViewportClient 跨 OpenLevel/ClientTravel 存活（属于 GameInstance），
	// 新关卡重生的 PlayerController 不会再调用 SetInputMode —— 不复位则进入关卡后完全无法控制
	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeGameOnly GameMode;
		PC->SetInputMode(GameMode);
		PC->bShowMouseCursor = false;
	}
}

void UCBaseMenuWidget::ReturnToTitle(const FString& MainMenuMapPath)
{
	// 地图解析：显式入参优先，其次本控件类默认值中配置的 DefaultMainMenuMap；均未配置打警告并跳过
	const FString ResolvedMapPath = !MainMenuMapPath.IsEmpty() ? MainMenuMapPath : DefaultMainMenuMap;
	if (ResolvedMapPath.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("[UCBaseMenuWidget] %s 返回标题失败：未指定主菜单地图（请在 WBP 类默认值中配置 DefaultMainMenuMap，或在调用时传入地图路径）"),
			*GetClass()->GetName());
		return;
	}

	APlayerController* PC = GetOwningPlayer();
	if (!PC && GetWorld())
	{
		PC = GetWorld()->GetFirstPlayerController();
	}

	if (PC)
	{
		// 客户端断开连接或单人模式统一使用 ClientTravel 加载主菜单地图
		PC->ClientTravel(ResolvedMapPath, TRAVEL_Absolute);
	}
	else if (UWorld* World = GetWorld())
	{
		UGameplayStatics::OpenLevel(World, FName(*ResolvedMapPath), true);
	}
}

void UCBaseMenuWidget::QuitGame()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		UKismetSystemLibrary::QuitGame(GetWorld(), PC, EQuitPreference::Quit, false);
	}
}

bool UCBaseMenuWidget::IsMultiplayerSession() const
{
	// 网络拓扑不是对局模式判据：listen server / standalone 上的模式差异统一读 GameState
	return UCGameFunctionLibrary::IsMultiplayerMatch(this);
}

void UCBaseMenuWidget::OpenSettings()
{
	// 设置系统后续接入；当前转发蓝图挂点
	BP_OnOpenSettings();
}

void UCBaseMenuWidget::PlayButtonClickSound() const
{
	if (ButtonClickSound)
	{
		UGameplayStatics::PlaySound2D(this, ButtonClickSound);
	}
}

void UCBaseMenuWidget::PlayButtonHoverSound() const
{
	if (ButtonHoverSound)
	{
		UGameplayStatics::PlaySound2D(this, ButtonHoverSound);
	}
}

void UCBaseMenuWidget::OpenLevelWithGameInput(const FString& MapPath, const FString& Options)
{
	RestoreGameInputMode();

	if (UWorld* World = GetWorld())
	{
		UGameplayStatics::OpenLevel(World, FName(*MapPath), true, Options);
	}
}
