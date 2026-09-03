// make by linshao

#include "UI/CSettingsWidget.h"
#include "Settings/CGameUserSettings.h"

UCSettingsWidget::UCSettingsWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UCSettingsWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 获取全局自定义设置单例
	UserSettings = UCGameUserSettings::GetActionDemoSettings();

	// 打开设置时，进入 UI 输入模式并显示鼠标光标
	ApplyUIInputMode();

	// 通知蓝图更新界面初始值（滑条、下拉框等）
	BP_OnRefreshUIFromSettings();
}

void UCSettingsWidget::ApplyAndSaveSettings()
{
	if (UserSettings)
	{
		UserSettings->ApplyAllSettings(false);
	}
}

void UCSettingsWidget::ResetToDefaults()
{
	if (UserSettings)
	{
		UserSettings->SetToDefaults();
		UserSettings->ApplyAllSettings(false);

		// 通知蓝图重新刷新控件位置
		BP_OnRefreshUIFromSettings();
	}
}

void UCSettingsWidget::CloseSettings()
{
	// 移除自身界面
	RemoveFromParent();
}

void UCSettingsWidget::SetFrameRateLimit(float InLimit)
{
	if (UserSettings)
	{
		UserSettings->SetCustomFrameRateLimit(InLimit);
	}
}

void UCSettingsWidget::SetOverallQualityLevel(int32 InQualityLevel)
{
	if (UserSettings)
	{
		UserSettings->SetCustomOverallQuality(InQualityLevel);
	}
}

void UCSettingsWidget::SetResolutionScale(float InScale)
{
	if (UserSettings)
	{
		UserSettings->SetCustomResolutionScale(InScale);
	}
}

void UCSettingsWidget::SetWindowMode(int32 InMode)
{
	if (UserSettings)
	{
		UserSettings->SetCustomFullscreenMode(InMode);
	}
}

void UCSettingsWidget::SetVSync(bool bEnable)
{
	if (UserSettings)
	{
		UserSettings->SetVSyncEnabled(bEnable);
	}
}

void UCSettingsWidget::SetMouseSensitivity(float InSensitivity)
{
	if (UserSettings)
	{
		UserSettings->MouseSensitivity = FMath::Clamp(InSensitivity, 0.1f, 3.0f);
	}
}

void UCSettingsWidget::SetLockOnTurnSpeed(float InSpeed)
{
	if (UserSettings)
	{
		UserSettings->LockOnTurnInterpSpeed = FMath::Clamp(InSpeed, 1.0f, 10.0f);
	}
}

void UCSettingsWidget::SetLockOnOcclusionCheck(bool bEnable)
{
	if (UserSettings)
	{
		UserSettings->bEnableLockOnOcclusionCheck = bEnable;
	}
}

void UCSettingsWidget::SetMasterVolume(float InVolume)
{
	if (UserSettings)
	{
		UserSettings->MasterVolume = FMath::Clamp(InVolume, 0.0f, 1.0f);
	}
}

void UCSettingsWidget::SetBGMVolume(float InVolume)
{
	if (UserSettings)
	{
		UserSettings->BGMVolume = FMath::Clamp(InVolume, 0.0f, 1.0f);
	}
}

void UCSettingsWidget::SetSFXVolume(float InVolume)
{
	if (UserSettings)
	{
		UserSettings->SFXVolume = FMath::Clamp(InVolume, 0.0f, 1.0f);
	}
}

float UCSettingsWidget::GetCurrentFrameRateLimit() const
{
	return UserSettings ? UserSettings->GetCustomFrameRateLimit() : 60.0f;
}

int32 UCSettingsWidget::GetCurrentOverallQuality() const
{
	return UserSettings ? UserSettings->GetCustomOverallQuality() : 2;
}

float UCSettingsWidget::GetCurrentResolutionScale() const
{
	return UserSettings ? UserSettings->GetCustomResolutionScale() : 1.0f;
}

int32 UCSettingsWidget::GetCurrentWindowMode() const
{
	return UserSettings ? UserSettings->GetCustomFullscreenMode() : 1;
}

bool UCSettingsWidget::GetCurrentVSync() const
{
	return UserSettings ? UserSettings->IsVSyncEnabled() : false;
}

float UCSettingsWidget::GetCurrentMouseSensitivity() const
{
	return UserSettings ? UserSettings->MouseSensitivity : 1.0f;
}

float UCSettingsWidget::GetCurrentLockOnTurnSpeed() const
{
	return UserSettings ? UserSettings->LockOnTurnInterpSpeed : 3.0f;
}

bool UCSettingsWidget::GetCurrentLockOnOcclusionCheck() const
{
	return UserSettings ? UserSettings->bEnableLockOnOcclusionCheck : true;
}

float UCSettingsWidget::GetCurrentMasterVolume() const
{
	return UserSettings ? UserSettings->MasterVolume : 1.0f;
}

float UCSettingsWidget::GetCurrentBGMVolume() const
{
	return UserSettings ? UserSettings->BGMVolume : 0.8f;
}

float UCSettingsWidget::GetCurrentSFXVolume() const
{
	return UserSettings ? UserSettings->SFXVolume : 0.8f;
}
