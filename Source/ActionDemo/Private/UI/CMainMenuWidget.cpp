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
	// 地图解析：显式入参优先，其次类默认值中配置的 DefaultSinglePlayerMap；均未配置打警告并跳过
	const FString ResolvedMapPath = !MapPath.IsEmpty() ? MapPath : DefaultSinglePlayerMap;
	if (ResolvedMapPath.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("[UCMainMenuWidget] %s 开始单人游戏失败：未指定地图（请在 WBP_MainMenu 类默认值中配置 DefaultSinglePlayerMap，或在调用时传入地图路径）"),
			*GetClass()->GetName());
		return;
	}

	// 恢复游戏输入后跳关（InputMode 不复位会导致进关后完全无法控制，见基类注释）
	OpenLevelWithGameInput(ResolvedMapPath);
}
