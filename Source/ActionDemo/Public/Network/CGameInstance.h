// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "CGameInstance.generated.h"

/** 加入房间结果：bSucceeded=false 时 Reason 为失败原因（引擎网络错误描述或加入超时） */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnJoinRoomResult, bool, bSucceeded, const FString&, Reason);

/**
 * 对局网络入口（需在 DefaultEngine.ini 的 GameMapsSettings.GameInstanceClass 注册）
 *
 * 职责：
 *  - 提供加入指定地址房间（JoinMatch）的接口，最终结果通过 OnJoinRoomResult 异步通知
 *  - 成功判定：地图加载完成（PostLoadMapWithWorld）且新世界是网络客户端世界，即已收到服务器下发的对局地图
 *  - 失败判定：引擎网络失败（连接拒绝/超时/版本不符等）、Travel 失败（非法地址等）、超时兜底
 */
UCLASS()
class ACTIONDEMO_API UCGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	virtual void Shutdown() override;

	/** 加入指定地址的房间，支持 "IP" 或 "IP:端口"（缺省端口 7777）；返回是否成功发起，最终结果走 OnJoinRoomResult */
	UFUNCTION(BlueprintCallable, Category = "MultiplayMenu")
	bool JoinMatch(const FString& ServerAddress);

	/** 加入房间结果（GameInstance 跨地图存活，成功回调也从这里发出） */
	UPROPERTY(BlueprintAssignable, Category = "MultiplayMenu")
	FOnJoinRoomResult OnJoinRoomResult;

private:
	void HandlePostLoadMap(UWorld* LoadedWorld);
	void HandleEngineNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
	void HandleEngineTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& FailureString);
	void HandleJoinTimeout();
	void FinishJoin(bool bSucceeded, const FString& Reason);

	/** 正在等待加入结果（发起后置位，出结果后复位，防止误响应后续的网络失败） */
	bool bWaitingJoinResult = false;
	FTimerHandle JoinTimeoutHandle;
};
