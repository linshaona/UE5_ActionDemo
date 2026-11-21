// make by linshao

#include "UI/CPauseMenuWidget.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"

void UCPauseMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 单人模式下冻结游戏世界；多人联机不能冻结世界
	if (!IsMultiplayerSession())
	{
		UGameplayStatics::SetGamePaused(GetWorld(), true);
	}

	// 清空已按住的按键状态（防止多人模式下切 UIOnly 时角色继续按原方向奔跑或卡蓄力）
	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->FlushPressedKeys();
	}

	// 捕获纯 UI 输入并显示鼠标：阻断多人模式下暂停期间的移动、视角、攻击与技能输入；
	// 再次按 Esc / P / 手柄菜单键由 NativeOnKeyDown 接管关闭
	ApplyUIInputMode();

	BindButtons();
}

FReply UCPauseMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::P || Key == EKeys::Gamepad_Special_Right)
	{
		if (!InKeyEvent.IsRepeat())
		{
			ResumeGame();
		}
		return FReply::Handled();
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UCPauseMenuWidget::BindButtons()
{
	// OnClicked 动态绑定要求无参 UFUNCTION 签名；带参的 ReturnToMainMenu 由 HandleTitleButtonClicked 中转
	if (ContinueButton)
	{
		ContinueButton->OnClicked.AddDynamic(this, &UCPauseMenuWidget::ResumeGame);
	}
	if (SettingsButton)
	{
		SettingsButton->OnClicked.AddDynamic(this, &UCPauseMenuWidget::OpenSettings);
	}
	if (TitleButton)
	{
		TitleButton->OnClicked.AddDynamic(this, &UCPauseMenuWidget::HandleTitleButtonClicked);
	}
	if (ExitButtom)
	{
		ExitButtom->OnClicked.AddDynamic(this, &UCPauseMenuWidget::QuitGame);
	}

	// 按钮缺失提示：控件树中按钮被改名/删除时能从日志直接定位
	UE_CLOG(!ContinueButton || !SettingsButton || !TitleButton || !ExitButtom, LogTemp, Warning,
		TEXT("[UCPauseMenuWidget] WBP 缺少按钮控件：Continue=%d Settings=%d Title=%d Exit=%d（控件树按钮需保持命名一致）"),
		ContinueButton != nullptr, SettingsButton != nullptr, TitleButton != nullptr, ExitButtom != nullptr);
}

void UCPauseMenuWidget::HandleTitleButtonClicked()
{
	ReturnToMainMenu();
}

void UCPauseMenuWidget::NativeDestruct()
{
	// 无论以何种途径销毁界面，都确保恢复世界运行
	if (!IsMultiplayerSession())
	{
		UGameplayStatics::SetGamePaused(GetWorld(), false);
	}

	Super::NativeDestruct();
}

void UCPauseMenuWidget::ResumeGame()
{
	// 解除暂停
	if (!IsMultiplayerSession())
	{
		UGameplayStatics::SetGamePaused(GetWorld(), false);
	}

	// 恢复游戏输入模式并隐藏鼠标光标
	RestoreGameInputMode();

	// 从父级移除销毁界面
	RemoveFromParent();
}

void UCPauseMenuWidget::RestartLevel()
{
	// 先解除暂停
	if (!IsMultiplayerSession())
	{
		UGameplayStatics::SetGamePaused(GetWorld(), false);
	}

	// 恢复游戏输入后重开当前关卡（UI 输入态不复位会导致重开后无法控制，见基类注释）
	RestoreGameInputMode();

	if (UWorld* World = GetWorld())
	{
		const FString CurrentLevelName = UGameplayStatics::GetCurrentLevelName(World, true);
		UGameplayStatics::OpenLevel(World, FName(*CurrentLevelName), true);
	}
}

void UCPauseMenuWidget::ReturnToMainMenu(const FString& MainMenuMapPath)
{
	// 先解除暂停
	if (!IsMultiplayerSession())
	{
		UGameplayStatics::SetGamePaused(GetWorld(), false);
	}

	ReturnToTitle(MainMenuMapPath);
}
