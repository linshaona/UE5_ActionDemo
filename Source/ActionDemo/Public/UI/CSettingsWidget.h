// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "UI/CBaseMenuWidget.h"
#include "CSettingsWidget.generated.h"

class UCGameUserSettings;
class SWidget;

/**
 * 设置菜单 UI 控件基类
 * 继承自项目统一的 UCBaseMenuWidget，提供与 UCGameUserSettings 交互的标准接口
 * 供蓝图 WBP_SettingsMenu 继承，实现滑条、下拉框、开关的自动初始化与保存应用
 */
UCLASS(Abstract)
class ACTIONDEMO_API UCSettingsWidget : public UCBaseMenuWidget
{
	GENERATED_BODY()

public:
	UCSettingsWidget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** 打开设置界面前所处的输入模式，关闭时据此还原，避免玩家被留在 UIOnly 中卡死 */
	enum class EPreviousInputMode : uint8
	{
		Unknown,    // 未捕获（如无 PlayerController），此时未改动过输入模式，关闭时不做还原
		UIOnly,     // 纯菜单页（主菜单等）中打开
		GameAndUI,  // 暂停/死亡菜单等浮于游戏上时打开
		GameOnly    // 游戏进行中直接打开
	};

	EPreviousInputMode PreviousInputMode = EPreviousInputMode::Unknown;

	/** 打开前持有键盘焦点的控件（父菜单的按钮），关闭后把焦点还给它 */
	TSharedPtr<SWidget> PreviousFocusedWidget;

	/** 按 PreviousInputMode 还原打开前的输入模式；只生效一次，执行后重置为 Unknown */
	void RestorePreviousInputMode();

	/** 缓存的自定义用户设置单例 */
	UPROPERTY(BlueprintReadOnly, Category = "Settings")
	TObjectPtr<UCGameUserSettings> UserSettings;

	// -------------------------------------------------------------------------
	// 供蓝图事件覆盖的 UI 同步通知
	// -------------------------------------------------------------------------

	/** 当设置数据加载完成，通知蓝图刷新各个控件（滑条位置、下拉框选中的 Index、开关状态） */
	UFUNCTION(BlueprintImplementableEvent, Category = "Settings", meta = (DisplayName = "On Refresh UI from Settings"))
	void BP_OnRefreshUIFromSettings();

public:
	// -------------------------------------------------------------------------
	// 核心操作：保存应用、重置默认、关闭返回
	// -------------------------------------------------------------------------

	/** 刷新并应用当前所有设置并写入磁盘 */
	UFUNCTION(BlueprintCallable, Category = "Settings")
	void ApplyAndSaveSettings();

	/** 恢复为推荐默认设置并刷新界面 */
	UFUNCTION(BlueprintCallable, Category = "Settings")
	void ResetToDefaults();

	/** 关闭设置菜单（自动恢复父菜单或游戏的输入模式） */
	UFUNCTION(BlueprintCallable, Category = "Settings")
	void CloseSettings();

	// -------------------------------------------------------------------------
	// 画面与显示操作快捷接口 (Video)
	// -------------------------------------------------------------------------

	/** 设置帧率上限 (传入 0, 30, 60, 120, 144) */
	UFUNCTION(BlueprintCallable, Category = "Settings|Video")
	void SetFrameRateLimit(float InLimit);

	/** 设置画质预设等级 (0:低, 1:中, 2:高, 3:史诗) */
	UFUNCTION(BlueprintCallable, Category = "Settings|Video")
	void SetOverallQualityLevel(int32 InQualityLevel);

	/** 设置渲染缩放 (0.5 ~ 1.0) */
	UFUNCTION(BlueprintCallable, Category = "Settings|Video")
	void SetResolutionScale(float InScale);

	/** 设置窗口模式 (0:全屏, 1:无边框窗口, 2:窗口化) */
	UFUNCTION(BlueprintCallable, Category = "Settings|Video")
	void SetWindowMode(int32 InMode);

	/** 设置垂直同步 */
	UFUNCTION(BlueprintCallable, Category = "Settings|Video")
	void SetVSync(bool bEnable);

	// -------------------------------------------------------------------------
	// 战斗与镜头操作快捷接口 (Controls & Combat Camera)
	// -------------------------------------------------------------------------

	/** 设置鼠标视角灵敏度 (0.1 ~ 3.0) */
	UFUNCTION(BlueprintCallable, Category = "Settings|Controls")
	void SetMouseSensitivity(float InSensitivity);

	/** 设置手柄右摇杆视角灵敏度 (0.1 ~ 3.0) */
	UFUNCTION(BlueprintCallable, Category = "Settings|Controls")
	void SetGamepadSensitivity(float InSensitivity);

	/** 设置锁定平滑转向速度 (1.0 ~ 10.0) */
	UFUNCTION(BlueprintCallable, Category = "Settings|CombatCamera")
	void SetLockOnTurnSpeed(float InSpeed);

	/** 设置锁定目标鼠标切换灵敏度 (0.1 ~ 3.0，调大更容易触发切换) */
	UFUNCTION(BlueprintCallable, Category = "Settings|CombatCamera")
	void SetLockOnSwitchSensitivity(float InSensitivity);

	/** 设置锁定视线遮挡自动断锁 */
	UFUNCTION(BlueprintCallable, Category = "Settings|CombatCamera")
	void SetLockOnOcclusionCheck(bool bEnable);

	// -------------------------------------------------------------------------
	// 音频音量快捷接口 (Audio)
	// -------------------------------------------------------------------------

	/** 设置主音量 (0.0 ~ 1.0) */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void SetMasterVolume(float InVolume);

	/** 设置背景音乐音量 (0.0 ~ 1.0) */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void SetBGMVolume(float InVolume);

	/** 设置音效音量 (0.0 ~ 1.0) */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void SetSFXVolume(float InVolume);

	// -------------------------------------------------------------------------
	// 数据读取辅助查询 (供下拉框、滑条初次设置显示值)
	// -------------------------------------------------------------------------

	UFUNCTION(BlueprintPure, Category = "Settings|Query")
	float GetCurrentFrameRateLimit() const;

	UFUNCTION(BlueprintPure, Category = "Settings|Query")
	int32 GetCurrentOverallQuality() const;

	UFUNCTION(BlueprintPure, Category = "Settings|Query")
	float GetCurrentResolutionScale() const;

	UFUNCTION(BlueprintPure, Category = "Settings|Query")
	int32 GetCurrentWindowMode() const;

	UFUNCTION(BlueprintPure, Category = "Settings|Query")
	bool GetCurrentVSync() const;

	UFUNCTION(BlueprintPure, Category = "Settings|Query")
	float GetCurrentMouseSensitivity() const;

	UFUNCTION(BlueprintPure, Category = "Settings|Query")
	float GetCurrentGamepadSensitivity() const;

	UFUNCTION(BlueprintPure, Category = "Settings|Query")
	float GetCurrentLockOnTurnSpeed() const;

	UFUNCTION(BlueprintPure, Category = "Settings|Query")
	float GetCurrentLockOnSwitchSensitivity() const;

	UFUNCTION(BlueprintPure, Category = "Settings|Query")
	bool GetCurrentLockOnOcclusionCheck() const;

	UFUNCTION(BlueprintPure, Category = "Settings|Query")
	float GetCurrentMasterVolume() const;

	UFUNCTION(BlueprintPure, Category = "Settings|Query")
	float GetCurrentBGMVolume() const;

	UFUNCTION(BlueprintPure, Category = "Settings|Query")
	float GetCurrentSFXVolume() const;
};
