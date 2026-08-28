// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CMainMenuWidget.generated.h"

/**
 * 主菜单基础 UI 控件（专供 WBP_MainMenu 继承）
 *
 * 职责：
 *  - 包含进入单人游戏、退出游戏接口
 *  - 自动设置 UI 模式与鼠标光标
 */
UCLASS()
class ACTIONDEMO_API UCMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UCMainMenuWidget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void NativeConstruct() override;

	/** 开始单人游戏 */
	UFUNCTION(BlueprintCallable, Category = "MainMenu")
	void StartSinglePlayer(const FString& MapPath = TEXT("/Game/ActionDemo/Maps/Level0"));

	/** 退出游戏 */
	UFUNCTION(BlueprintCallable, Category = "MainMenu")
	void QuitGame();
};
