// make by linshao

#include "Settings/CGameUserSettings.h"

UCGameUserSettings::UCGameUserSettings()
{
	// 默认锁帧为 60 FPS，防止初次进入游戏时显卡满载风扇狂转
	FrameRateLimit = 60.0f;
}

UCGameUserSettings* UCGameUserSettings::GetActionDemoSettings()
{
	return Cast<UCGameUserSettings>(UGameUserSettings::GetGameUserSettings());
}

void UCGameUserSettings::SetCustomFrameRateLimit(float InFrameRateLimit)
{
	SetFrameRateLimit(FMath::Max(0.0f, InFrameRateLimit));
}

float UCGameUserSettings::GetCustomFrameRateLimit() const
{
	return GetFrameRateLimit();
}

void UCGameUserSettings::SetCustomOverallQuality(int32 InQualityLevel)
{
	SetOverallScalabilityLevel(InQualityLevel);
}

int32 UCGameUserSettings::GetCustomOverallQuality() const
{
	return GetOverallScalabilityLevel();
}

void UCGameUserSettings::SetCustomResolutionScale(float InScaleNormalized)
{
	SetResolutionScaleNormalized(FMath::Clamp(InScaleNormalized, 0.5f, 1.0f));
}

float UCGameUserSettings::GetCustomResolutionScale() const
{
	return GetResolutionScaleNormalized();
}

void UCGameUserSettings::SetCustomFullscreenMode(int32 InWindowMode)
{
	switch (InWindowMode)
	{
	case 0:
		SetFullscreenMode(EWindowMode::Fullscreen);
		break;
	case 1:
		SetFullscreenMode(EWindowMode::WindowedFullscreen);
		break;
	case 2:
	default:
		SetFullscreenMode(EWindowMode::Windowed);
		break;
	}
}

int32 UCGameUserSettings::GetCustomFullscreenMode() const
{
	switch (GetFullscreenMode())
	{
	case EWindowMode::Fullscreen:
		return 0;
	case EWindowMode::WindowedFullscreen:
		return 1;
	case EWindowMode::Windowed:
	default:
		return 2;
	}
}

void UCGameUserSettings::ApplyAllSettings(bool bCheckForCommandLineOverrides)
{
	// 应用引擎基础画质与分辨率设置
	ApplySettings(bCheckForCommandLineOverrides);

	// 保存至本地 Saved/Config/Windows/GameUserSettings.ini
	SaveSettings();

	// 广播事件通知 UI、战斗锁定组件等刷新对应参数
	OnSettingsApplied.Broadcast();
}

void UCGameUserSettings::SetToDefaults()
{
	Super::SetToDefaults();

	FrameRateLimit = 60.0f;
	MouseSensitivity = 1.0f;
	GamepadLookSensitivity = 1.0f;
	LockOnTurnInterpSpeed = 3.0f;
	LockOnSwitchSensitivity = 1.0f;
	LockedPitchOffset = -20.0f;
	bEnableLockOnOcclusionCheck = true;

	MasterVolume = 1.0f;
	BGMVolume = 0.8f;
	SFXVolume = 0.8f;
}
