// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "CGameUserSettings.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnActionDemoSettingsApplied);

/**
 * ActionDemo 自定义游戏用户设置类
 * 继承自 UGameUserSettings，持久化存储玩家的画质、帧率、音频与操作镜头偏好
 */
UCLASS(BlueprintType, Blueprintable)
class ACTIONDEMO_API UCGameUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	UCGameUserSettings();

	/** 获取当前设置单例实例（蓝图/C++ 通用便捷接口） */
	UFUNCTION(BlueprintPure, Category = "ActionDemo|Settings")
	static UCGameUserSettings* GetActionDemoSettings();

	// -------------------------------------------------------------------------
	// 基础画质与显示辅助接口 (Video & Display)
	// -------------------------------------------------------------------------

	/** 设置目标帧率限制 (0 表示无限制，常用 30, 60, 120, 144) */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Settings|Video")
	void SetCustomFrameRateLimit(float InFrameRateLimit);

	/** 获取当前帧率限制 (0 表示无限制) */
	UFUNCTION(BlueprintPure, Category = "ActionDemo|Settings|Video")
	float GetCustomFrameRateLimit() const;

	/** 设置全局画质预设等级 (0: 低, 1: 中, 2: 高, 3: 史诗) */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Settings|Video")
	void SetCustomOverallQuality(int32 InQualityLevel);

	/** 获取全局画质预设等级 (-1 表示自定义混搭，0: 低, 1: 中, 2: 高, 3: 史诗) */
	UFUNCTION(BlueprintPure, Category = "ActionDemo|Settings|Video")
	int32 GetCustomOverallQuality() const;

	/** 设置渲染分辨率百分比缩放 (50% ~ 100%，对应 0.5f ~ 1.0f) */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Settings|Video")
	void SetCustomResolutionScale(float InScaleNormalized);

	/** 获取渲染分辨率百分比缩放 (0.5f ~ 1.0f) */
	UFUNCTION(BlueprintPure, Category = "ActionDemo|Settings|Video")
	float GetCustomResolutionScale() const;

	/** 设置窗口显示模式 (0: 全屏, 1: 无边框窗口, 2: 窗口化) */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Settings|Video")
	void SetCustomFullscreenMode(int32 InWindowMode);

	/** 获取窗口显示模式 (0: 全屏, 1: 无边框窗口, 2: 窗口化) */
	UFUNCTION(BlueprintPure, Category = "ActionDemo|Settings|Video")
	int32 GetCustomFullscreenMode() const;

	// -------------------------------------------------------------------------
	// 基础操作与战斗镜头设置 (Gameplay & Camera)
	// -------------------------------------------------------------------------

	/** 鼠标视角移动灵敏度 (0.1 ~ 3.0，默认 1.0) */
	UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Settings|Controls", meta = (ClampMin = "0.1", ClampMax = "3.0"))
	float MouseSensitivity{1.0f};

	/** 手柄右摇杆视角灵敏度 (0.1 ~ 3.0，默认 1.0) */
	UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Settings|Controls", meta = (ClampMin = "0.1", ClampMax = "3.0"))
	float GamepadLookSensitivity{1.0f};

	/** 目标锁定镜头平滑旋转插值速度 (1.0 ~ 10.0，默认 3.0) */
	UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Settings|CombatCamera", meta = (ClampMin = "1.0", ClampMax = "10.0"))
	float LockOnTurnInterpSpeed{3.0f};

	/** 锁定目标鼠标切换灵敏度 (0.1 ~ 3.0，默认 1.0；调大 = 累积阈值降低 = 更容易触发切换) */
	UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Settings|CombatCamera", meta = (ClampMin = "0.1", ClampMax = "3.0"))
	float LockOnSwitchSensitivity{1.0f};

	/** 锁定镜头俯仰高低偏移角度 (-45.0 ~ 10.0，默认 -20.0) */
	UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Settings|CombatCamera")
	float LockedPitchOffset{-20.0f};

	/** 是否启用锁定目标视线遮挡自动断锁检测 */
	UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Settings|CombatCamera")
	bool bEnableLockOnOcclusionCheck{true};

	// -------------------------------------------------------------------------
	// 基础音频音量设置 (Audio)
	// -------------------------------------------------------------------------

	/** 主音量 (0.0 ~ 1.0) */
	UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Settings|Audio", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MasterVolume{1.0f};

	/** 背景音乐音量 (0.0 ~ 1.0) */
	UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Settings|Audio", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BGMVolume{0.8f};

	/** 战斗打击与环境音效音量 (0.0 ~ 1.0) */
	UPROPERTY(config, EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Settings|Audio", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SFXVolume{0.8f};

	// -------------------------------------------------------------------------
	// 应用与保存
	// -------------------------------------------------------------------------

	/** 统一应用并保存所有设置（保存到本地 GameUserSettings.ini，并广播变更事件） */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Settings")
	void ApplyAllSettings(bool bCheckForCommandLineOverrides = false);

	/** 设置应用广播委托，供 UI、战斗组件或音效管理器监听刷新 */
	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|Settings")
	FOnActionDemoSettingsApplied OnSettingsApplied;

	/** 重写 UGameUserSettings 的生命周期函数以加载自定义参数默认值 */
	virtual void SetToDefaults() override;
};
