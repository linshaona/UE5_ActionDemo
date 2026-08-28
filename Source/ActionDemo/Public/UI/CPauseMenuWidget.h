// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CPauseMenuWidget.generated.h"

/**
 * 暂停菜单基础 UI 控件
 *
 * 职责：
 *  - 自动管理单人/多人环境下的游戏暂停（单人物理冻结世界，多人仅捕获输入与呼出界面）
 *  - 弹出时自动切换为 UI 输入模式并显示鼠标；关闭时安全恢复 GameOnly 输入并隐藏鼠标
 *  - 提供继续游戏（Resume）、重新开始（Restart）、返回主菜单（ReturnToMainMenu）、退出游戏（QuitGame）的标准接口
 */
UCLASS()
class ACTIONDEMO_API UCPauseMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UCPauseMenuWidget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** 继续游戏（解除暂停、隐藏 UI 并恢复视角输入） */
	UFUNCTION(BlueprintCallable, Category = "PauseMenu")
	void ResumeGame();

	/** 重新开始当前关卡 */
	UFUNCTION(BlueprintCallable, Category = "PauseMenu")
	void RestartLevel();

	/** 返回主菜单地图（单人/房主/客户端安全退出并断开连接） */
	UFUNCTION(BlueprintCallable, Category = "PauseMenu")
	void ReturnToMainMenu(const FString& MainMenuMapPath = TEXT("/Game/ActionDemo/Maps/L_MainMenu"));

	/** 退出游戏客户端 */
	UFUNCTION(BlueprintCallable, Category = "PauseMenu")
	void QuitGame();

	/** 判断当前是否处于多人联机对局中 */
	UFUNCTION(BlueprintPure, Category = "PauseMenu")
	bool IsMultiplayerSession() const;
};
