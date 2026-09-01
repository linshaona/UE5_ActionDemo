// make by linshao

#include "UI/CMultiplayMenuWidget.h"

#include "Kismet/GameplayStatics.h"
#include "Network/CNetCommands.h"

void UCMultiplayMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UCGameInstance* GameInstance = Cast<UCGameInstance>(GetGameInstance()))
	{
		GameInstance->OnJoinRoomResult.AddDynamic(this, &UCMultiplayMenuWidget::HandleJoinRoomResult);
	}

	// 多人菜单为纯 UI 页：接管输入并显示鼠标
	ApplyUIInputMode();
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
	const int32 ActualPort = Port > 0 ? Port : CDefaultNetPort;
	OpenLevelWithGameInput(MapPath, FString::Printf(TEXT("?listen?port=%d?game=/Script/ActionDemo.ACCoopMatchGameMode"), ActualPort));
}

void UCMultiplayMenuWidget::HostPvPMatch(const FString& MapPath, int32 Port)
{
	const int32 ActualPort = Port > 0 ? Port : CDefaultNetPort;
	OpenLevelWithGameInput(MapPath, FString::Printf(TEXT("?listen?port=%d?game=/Script/ActionDemo.ACPvPMatchGameMode"), ActualPort));
}

bool UCMultiplayMenuWidget::JoinMatch(const FString& ServerAddress)
{
	RestoreGameInputMode();

	// 发起与结果判定都在 GameInstance（跨地图存活），这里只做转发
	UCGameInstance* GameInstance = Cast<UCGameInstance>(GetGameInstance());
	return GameInstance ? GameInstance->JoinMatch(ServerAddress) : false;
}

void UCMultiplayMenuWidget::HandleJoinRoomResult(bool bSucceeded, const FString& Reason)
{
	OnJoinFinished.Broadcast(bSucceeded, Reason);
}
