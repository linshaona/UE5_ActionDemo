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

	/** 开始单人游戏 */
	UFUNCTION(BlueprintCallable, Category = "MainMenu")
	void StartSinglePlayer(const FString& MapPath = TEXT("/Game/ActionDemo/Maps/Level0"));
};
