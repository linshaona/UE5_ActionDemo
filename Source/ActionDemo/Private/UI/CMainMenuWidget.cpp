// make by linshao

#include "UI/CMainMenuWidget.h"

void UCMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 主菜单为纯 UI 页：接管输入并显示鼠标
	ApplyUIInputMode();
}

void UCMainMenuWidget::StartSinglePlayer(const FString& MapPath)
{
	// 恢复游戏输入后跳关（InputMode 不复位会导致进关后完全无法控制，见基类注释）
	OpenLevelWithGameInput(MapPath);
}
