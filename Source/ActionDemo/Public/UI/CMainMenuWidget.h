// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "UI/CBaseMenuWidget.h"
#include "CMainMenuWidget.generated.h"

/**
 * 主菜单基础 UI 控件（专供 WBP_MainMenu 继承）
 *
 * 职责：
 *  - 进入单人游戏（返回标题/退出游戏/设置等公共能力由 UCBaseMenuWidget 提供）
 *  - 打开时自动设置 UI 模式与鼠标光标
 */
UCLASS()
class ACTIONDEMO_API UCMainMenuWidget : public UCBaseMenuWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;

	/** 开始单人游戏。地图解析顺序：入参 MapPath → DefaultSinglePlayerMap 属性，均未配置打 UE_LOG Warning（地图路径在 WBP 子类中配置，不在 C++ 硬编码） */
	UFUNCTION(BlueprintCallable, Category = "MainMenu")
	void StartSinglePlayer(const FString& MapPath = TEXT(""));

	/** 单人模式默认进入的地图路径：在 WBP_MainMenu 的类默认值中配置 */
	UPROPERTY(EditDefaultsOnly, Category = "MainMenu")
	FString DefaultSinglePlayerMap;
};
