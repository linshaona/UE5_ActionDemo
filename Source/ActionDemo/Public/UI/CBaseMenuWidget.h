// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CBaseMenuWidget.generated.h"

class USoundBase;

/**
 * 菜单控件基类：统一各菜单（主菜单/多人菜单/暂停菜单/死亡界面）的公共能力
 *
 *  - 输入模式切换：UI 模式（纯菜单页）、GameAndUI 模式（菜单浮于游戏中，如暂停/死亡）、恢复 Game 模式
 *  - 返回标题（主菜单地图；客户端断开连接与单人统一 ClientTravel）
 *  - 退出游戏、多人环境判断
 *  - 设置入口挂点（设置系统后续接入）
 *
 * 各子类只保留自身业务（开房间、开始游戏、暂停管理等），WBP 中的按钮直接连线到这些函数。
 */
UCLASS()
class ACTIONDEMO_API UCBaseMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UCBaseMenuWidget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/** 切换为 UI 输入模式并显示鼠标（纯菜单页：主菜单/多人菜单） */
	UFUNCTION(BlueprintCallable, Category = "Menu")
	void ApplyUIInputMode();

	/** 切换为 GameAndUI 输入模式并显示鼠标（游戏中弹出的菜单：暂停/死亡，视角仍可转动） */
	UFUNCTION(BlueprintCallable, Category = "Menu")
	void ApplyGameAndUIInputMode();

	/** 恢复游戏输入模式并隐藏鼠标（跳关/进对局/关闭菜单前调用） */
	UFUNCTION(BlueprintCallable, Category = "Menu")
	void RestoreGameInputMode();

	/** 返回标题（主菜单地图；客户端断开连接与单人统一 ClientTravel）。地图解析顺序：入参 MainMenuMapPath → DefaultMainMenuMap 属性，均未配置打 UE_LOG Warning */
	UFUNCTION(BlueprintCallable, Category = "Menu")
	void ReturnToTitle(const FString& MainMenuMapPath = TEXT(""));

	/** 退出游戏客户端 */
	UFUNCTION(BlueprintCallable, Category = "Menu")
	void QuitGame();

	/** 判断当前是否处于多人联机环境 */
	UFUNCTION(BlueprintPure, Category = "Menu")
	bool IsMultiplayerSession() const;

	/** 打开设置（当前为挂点：设置界面在蓝图事件中实现，后续有设置系统时在此接入） */
	UFUNCTION(BlueprintCallable, Category = "Menu")
	void OpenSettings();

	/** 播放本地 UI 按钮点击音效（纯本地 2D 播放，未配置 ButtonClickSound 时静默跳过） */
	UFUNCTION(BlueprintCallable, Category = "Menu|Audio")
	void PlayButtonClickSound() const;

	/** 播放本地 UI 按钮悬停音效（纯本地 2D 播放，未配置 ButtonHoverSound 时静默跳过） */
	UFUNCTION(BlueprintCallable, Category = "Menu|Audio")
	void PlayButtonHoverSound() const;

protected:
	/** 默认主菜单地图路径：在菜单 WBP 子类（WBP_MainMenu / WBP_PauseMenu 等）的类默认值中配置；入参未显式指定地图时使用 */
	UPROPERTY(EditDefaultsOnly, Category = "Menu")
	FString DefaultMainMenuMap;

	/** UI 按钮点击音效（在各菜单 WBP 子类默认配置，可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Menu|Audio")
	TObjectPtr<USoundBase> ButtonClickSound;

	/** UI 按钮悬停音效（在各菜单 WBP 子类默认配置，可选） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Menu|Audio")
	TObjectPtr<USoundBase> ButtonHoverSound;

	/** 蓝图事件：点击设置 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Menu", meta = (DisplayName = "On Open Settings"))
	void BP_OnOpenSettings();

	/** 恢复游戏输入后跳转关卡（开始游戏/建房等进局跳转的统一入口；Options 形如 "?listen?port=7777"） */
	void OpenLevelWithGameInput(const FString& MapPath, const FString& Options = TEXT(""));
};
