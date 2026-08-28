// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Network/CGameInstance.h"
#include "CMultiplayMenuWidget.generated.h"

/**
 * 多人联机菜单基础 UI 控件（专供 WBP_MultiplayMenu 继承）
 *
 * 职责：
 *  - 提供创建协作讨伐 Boss 房间（HostCoop）、创建 PvP 房间（HostPvP）、加入指定 IP 房间（JoinMatch）的底层网络接口
 *  - 自动设置 UI 模式与鼠标光标
 */
UCLASS()
class ACTIONDEMO_API UCMultiplayMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UCMultiplayMenuWidget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** 创建协作讨伐 Boss 房间（Listen Server），可自定义端口（默认 7777） */
	UFUNCTION(BlueprintCallable, Category = "MultiplayMenu")
	void HostCoopMatch(const FString& MapPath = TEXT("/Game/ActionDemo/Maps/Level0"), int32 Port = 7777);

	/** 创建 PvP 对决房间（Listen Server），可自定义端口（默认 7777） */
	UFUNCTION(BlueprintCallable, Category = "MultiplayMenu")
	void HostPvPMatch(const FString& MapPath = TEXT("/Game/ActionDemo/Maps/Level0"), int32 Port = 7777);

	/** 加入指定地址的房间，支持 "IP" 或 "IP:端口"（缺省端口 7777）；返回是否成功发起加入（实际连接结果异步未知） */
	UFUNCTION(BlueprintCallable, Category = "MultiplayMenu")
	bool JoinMatch(const FString& ServerAddress = TEXT("127.0.0.1"));

	/** 加入房间结果转播（来自 GameInstance 的 OnJoinRoomResult）：失败时菜单仍在屏幕上可收到；成功时本控件已随旧地图销毁，收不到回调 */
	UPROPERTY(BlueprintAssignable, Category = "MultiplayMenu")
	FOnJoinRoomResult OnJoinFinished;

	/** 加入结果转播处理 */
	UFUNCTION()
	void HandleJoinRoomResult(bool bSucceeded, const FString& Reason);
};
