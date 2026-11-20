// make by linshao

#include "UI/CSettingsWidget.h"
#include "Network/CGameInstance.h"
#include "Settings/CGameUserSettings.h"

#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"

UCSettingsWidget::UCSettingsWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UCSettingsWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 获取全局自定义设置单例
	UserSettings = UCGameUserSettings::GetActionDemoSettings();

	// 进入设置界面前先记录当前输入模式与键盘焦点，关闭时原样还原
	// UIOnly: IgnoreInput=true + 光标可见；GameAndUI: IgnoreInput=false + 光标可见；GameOnly: IgnoreInput=false + 光标隐藏
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (UGameViewportClient* GameViewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
		{
			const bool bIgnoreInput = GameViewport->IgnoreInput();
			if (bIgnoreInput && PC->bShowMouseCursor)
			{
				PreviousInputMode = EPreviousInputMode::UIOnly;
			}
			else if (PC->bShowMouseCursor)
			{
				PreviousInputMode = EPreviousInputMode::GameAndUI;
			}
			else
			{
				PreviousInputMode = EPreviousInputMode::GameOnly;
			}
		}

		if (PreviousInputMode != EPreviousInputMode::GameOnly && PreviousInputMode != EPreviousInputMode::Unknown)
		{
			// 在 ApplyUIInputMode 抢走焦点之前记下父菜单当前焦点控件
			if (const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer())
			{
				PreviousFocusedWidget = FSlateApplication::Get().GetUserFocusedWidget(LocalPlayer->GetControllerId());
			}
		}
	}

	// 打开设置时，进入 UI 输入模式并显示鼠标光标
	ApplyUIInputMode();

	// 通知蓝图更新界面初始值（滑条、下拉框等）
	BP_OnRefreshUIFromSettings();
}

void UCSettingsWidget::NativeDestruct()
{
	// 覆盖被外部直接 RemoveFromParent、或切图销毁等绕过 CloseSettings 的路径
	RestorePreviousInputMode();

	Super::NativeDestruct();
}

void UCSettingsWidget::RestorePreviousInputMode()
{
	// Unknown 表示从未捕获（构造时无 PC，或已还原过一次），此情况下输入模式不是我们改的，不动
	if (PreviousInputMode == EPreviousInputMode::Unknown)
	{
		return;
	}

	if (APlayerController* PC = GetOwningPlayer())
	{
		switch (PreviousInputMode)
		{
		case EPreviousInputMode::UIOnly:
			{
				FInputModeUIOnly InputMode;
				if (PreviousFocusedWidget.IsValid())
				{
					InputMode.SetWidgetToFocus(PreviousFocusedWidget.ToSharedRef());
				}
				InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
				PC->SetInputMode(InputMode);
				PC->bShowMouseCursor = true;
			}
			break;

		case EPreviousInputMode::GameAndUI:
			{
				FInputModeGameAndUI InputMode;
				if (PreviousFocusedWidget.IsValid())
				{
					InputMode.SetWidgetToFocus(PreviousFocusedWidget.ToSharedRef());
				}
				InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
				PC->SetInputMode(InputMode);
				PC->bShowMouseCursor = true;
			}
			break;

		case EPreviousInputMode::GameOnly:
			{
				FInputModeGameOnly InputMode;
				PC->SetInputMode(InputMode);
				PC->bShowMouseCursor = false;
			}
			break;

		default:
			break;
		}
	}

	PreviousInputMode = EPreviousInputMode::Unknown;
	PreviousFocusedWidget.Reset();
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
	// 移除自身界面（RemoveFromParent 会触发 NativeDestruct，在其中还原打开前的输入模式）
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

void UCSettingsWidget::SetGamepadSensitivity(float InSensitivity)
{
	if (UserSettings)
	{
		UserSettings->GamepadLookSensitivity = FMath::Clamp(InSensitivity, 0.1f, 3.0f);
	}
}

void UCSettingsWidget::SetLockOnTurnSpeed(float InSpeed)
{
	if (UserSettings)
	{
		UserSettings->LockOnTurnInterpSpeed = FMath::Clamp(InSpeed, 1.0f, 10.0f);
	}
}

void UCSettingsWidget::SetLockOnSwitchSensitivity(float InSensitivity)
{
	if (UserSettings)
	{
		UserSettings->LockOnSwitchSensitivity = FMath::Clamp(InSensitivity, 0.1f, 3.0f);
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
		if (UCGameInstance* GI = GetGameInstance<UCGameInstance>())
		{
			GI->ApplyAudioVolumes();
		}
	}
}

void UCSettingsWidget::SetBGMVolume(float InVolume)
{
	if (UserSettings)
	{
		UserSettings->BGMVolume = FMath::Clamp(InVolume, 0.0f, 1.0f);
		if (UCGameInstance* GI = GetGameInstance<UCGameInstance>())
		{
			GI->ApplyAudioVolumes();
		}
	}
}

void UCSettingsWidget::SetSFXVolume(float InVolume)
{
	if (UserSettings)
	{
		UserSettings->SFXVolume = FMath::Clamp(InVolume, 0.0f, 1.0f);
		if (UCGameInstance* GI = GetGameInstance<UCGameInstance>())
		{
			GI->ApplyAudioVolumes();
		}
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

float UCSettingsWidget::GetCurrentGamepadSensitivity() const
{
	return UserSettings ? UserSettings->GamepadLookSensitivity : 1.0f;
}

float UCSettingsWidget::GetCurrentLockOnTurnSpeed() const
{
	return UserSettings ? UserSettings->LockOnTurnInterpSpeed : 3.0f;
}

float UCSettingsWidget::GetCurrentLockOnSwitchSensitivity() const
{
	return UserSettings ? UserSettings->LockOnSwitchSensitivity : 1.0f;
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
