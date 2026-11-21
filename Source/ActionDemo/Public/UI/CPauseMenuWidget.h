// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Components/Button.h"
#include "UI/CBaseMenuWidget.h"
#include "CPauseMenuWidget.generated.h"

/**
 * 暂停菜单基础 UI 控件
 *
 * 职责：
 *  - 自动管理单人/多人环境下的游戏暂停（单人物理冻结世界，多人仅捕获输入与呼出界面）
 *  - 提供继续游戏（Resume）、重新开始（Restart）标准接口
 *  - 返回主菜单（ReturnToMainMenu）/退出游戏/多人环境判断等公共能力由 UCBaseMenuWidget 提供
 *  - 控件树按钮由 BindButtons 按名字绑定（ContinueButton/SettingsButton/TitleButton/ExitButtom）
 */
UCLASS()
class ACTIONDEMO_API UCPauseMenuWidget : public UCBaseMenuWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	/** 继续游戏（解除暂停、隐藏 UI 并恢复视角输入） */
	UFUNCTION(BlueprintCallable, Category = "PauseMenu")
	void ResumeGame();

	/** 重新开始当前关卡 */
	UFUNCTION(BlueprintCallable, Category = "PauseMenu")
	void RestartLevel();

	/** 返回主菜单地图（基类 ReturnToTitle 的旧名兼容包装，已有 WBP 连线不受影响）。地图解析顺序：入参 → 基类 DefaultMainMenuMap 属性，均未配置打 UE_LOG Warning */
	UFUNCTION(BlueprintCallable, Category = "PauseMenu")
	void ReturnToMainMenu(const FString& MainMenuMapPath = TEXT(""));

protected:
	/** 继续游戏按钮 */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UButton> ContinueButton;

	/** 设置按钮（点击走基类 OpenSettings 挂点） */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UButton> SettingsButton;

	/** 返回标题按钮 */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UButton> TitleButton;

	/** 退出游戏按钮（WBP 控件树中即拼写为 ExitButtom，绑定按该名字匹配） */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UButton> ExitButtom;

private:
	/** 按控件名绑定 WBP 中的按钮到 C++ 接口；缺失打警告便于发现控件改名 */
	void BindButtons();

	/** 返回标题按钮回调：OnClicked 需无参 UFUNCTION 签名，地图经基类 DefaultMainMenuMap 解析 */
	UFUNCTION()
	void HandleTitleButtonClicked();
};
