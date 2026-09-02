// make by linshao

#include "UI/CMultiplayMenuWidget.h"

#include "GameFramework/PlayerController.h"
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
	// UE 不消费 URL 的 ?port= 选项，须先覆写 FURL 默认端口，?listen 开局才会绑定指定端口
	FCNetCommands::ApplyListenPort(Port);

	// OpenLevel 会自动在 Options 前补 "?"，这里不要再带（否则 URL 出现 "??" 与空 option）
	OpenLevelWithGameInput(MapPath, TEXT("listen?game=/Script/ActionDemo.ACCoopMatchGameMode"));
}

void UCMultiplayMenuWidget::HostPvPMatch(const FString& MapPath, int32 Port)
{
	FCNetCommands::ApplyListenPort(Port);
	OpenLevelWithGameInput(MapPath, TEXT("listen?game=/Script/ActionDemo.ACPvPMatchGameMode"));
}

bool UCMultiplayMenuWidget::JoinMatch(const FString& ServerAddress)
{
	RestoreGameInputMode();
	const FString Address = ServerAddress.TrimStartAndEnd();

	// 优先走 GameInstance（带超时与结果回调）；控件未绑定 LocalPlayer 时 GetGameInstance() 为空，回落 World 的
	UWorld* World = GetWorld();
	UGameInstance* WorldGI = World ? World->GetGameInstance() : nullptr;
	UCGameInstance* GameInstance = Cast<UCGameInstance>(GetGameInstance());
	if (!GameInstance && WorldGI)
	{
		GameInstance = Cast<UCGameInstance>(WorldGI);
	}

	// 诊断：打印世界 GI 的实际类全名。若不是 UCGameInstance，说明 GameInstanceClass 未生效或类注册损坏
	UE_LOG(LogTemp, Warning, TEXT("[MultiMenu] UI JoinMatch '%s' | 世界=%s | 世界GI=%s (实际类: %s)"),
		*Address, *GetNameSafe(World), *GetNameSafe(WorldGI),
		WorldGI ? *WorldGI->GetClass()->GetPathName() : TEXT(""));

	if (GameInstance)
	{
		return GameInstance->JoinMatch(Address);
	}

	// 兜底：与 ActionDemo.Join 控制台命令完全一致的直连路径（无超时回调，但保证 Join 始终可用）
	if (World)
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			UE_LOG(LogTemp, Warning, TEXT("[MultiMenu] GameInstance 不可用，回落控制台同款直连 %s"), *Address);
			PC->ClientTravel(Address, TRAVEL_Absolute);
			return true;
		}
	}
	return false;
}

void UCMultiplayMenuWidget::HandleJoinRoomResult(bool bSucceeded, const FString& Reason)
{
	OnJoinFinished.Broadcast(bSucceeded, Reason);
}
