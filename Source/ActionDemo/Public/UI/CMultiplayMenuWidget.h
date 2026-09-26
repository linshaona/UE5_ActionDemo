// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "UI/CBaseMenuWidget.h"
#include "Network/CGameInstance.h"
#include "CMultiplayMenuWidget.generated.h"

class AGameModeBase;

/**
 * 多人联机菜单基础 UI 控件（专供 WBP_MultiplayMenu 继承）
 *
 * 职责：
 *  - 提供创建协作讨伐 Boss 房间（HostCoop）、创建 PvP 房间（HostPvP）、加入指定 IP 房间（JoinMatch）的底层网络接口
 *  - 打开时自动设置 UI 模式与鼠标光标（返回标题/退出等公共能力由 UCBaseMenuWidget 提供）
 */
UCLASS()
class ACTIONDEMO_API UCMultiplayMenuWidget : public UCBaseMenuWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** 创建协作讨伐 Boss 房间（Listen Server），可自定义端口（默认 7777）。地图解析顺序：入参 MapPath → DefaultCoopMatchMap 属性，均未配置打 UE_LOG Warning */
	UFUNCTION(BlueprintCallable, Category = "MultiplayMenu")
	void HostCoopMatch(const FString& MapPath = TEXT(""), int32 Port = 7777);

	/** 创建 PvP 对决房间（Listen Server），可自定义端口（默认 7777）。地图解析顺序：入参 MapPath → DefaultPvPMatchMap 属性，均未配置打 UE_LOG Warning */
	UFUNCTION(BlueprintCallable, Category = "MultiplayMenu")
	void HostPvPMatch(const FString& MapPath = TEXT(""), int32 Port = 7777);

	/** 加入指定地址的房间，支持 "IP" 或 "IP:端口"（缺省端口 7777）；返回是否成功发起加入（实际连接结果异步未知） */
	UFUNCTION(BlueprintCallable, Category = "MultiplayMenu")
	bool JoinMatch(const FString& ServerAddress = TEXT("127.0.0.1"));

	/** 协作对局默认地图（如 /Game/ActionDemo/Maps/Level1）：在 WBP_MultiplayMenu 的类默认值中配置；建房入参未显式指定地图时使用 */
	UPROPERTY(EditDefaultsOnly, Category = "MultiplayMenu")
	FString DefaultCoopMatchMap;

	/** PvP 对局默认地图（如 /Game/ActionDemo/Maps/PvpMap）：在 WBP_MultiplayMenu 的类默认值中配置；建房入参未显式指定地图时使用 */
	UPROPERTY(EditDefaultsOnly, Category = "MultiplayMenu")
	FString DefaultPvPMatchMap;

	/** 协作讨伐 Boss 模式的 GameMode 类：在 WBP_MultiplayMenu 的类默认值中配置（如 BP_CoopMatchGameMode）；未配置时建房打 UE_LOG Warning */
	UPROPERTY(EditDefaultsOnly, Category = "MultiplayMenu")
	TSubclassOf<AGameModeBase> CoopGameModeClass;

	/** PvP 对决模式的 GameMode 类：在 WBP_MultiplayMenu 的类默认值中配置（如 BP_PvPMatchGameMode）；未配置时建房打 UE_LOG Warning */
	UPROPERTY(EditDefaultsOnly, Category = "MultiplayMenu")
	TSubclassOf<AGameModeBase> PvPGameModeClass;

	/** 加入房间结果转播（来自 GameInstance 的 OnJoinRoomResult）：失败时菜单仍在屏幕上可收到；成功时本控件已随旧地图销毁，收不到回调 */
	UPROPERTY(BlueprintAssignable, Category = "MultiplayMenu")
	FOnJoinRoomResult OnJoinFinished;

	/** 加入结果转播处理 */
	UFUNCTION()
	void HandleJoinRoomResult(bool bSucceeded, const FString& Reason);
};
