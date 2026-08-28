// make by linshao

#include "Notify/CMoveCancelWindow.h"
#include "GameplayTags/Tags.h"

UCMoveCancelWindow::UCMoveCancelWindow()
{
	// 覆盖父类默认的 Window.Cancel：本窗口赋予移动取消标签（赋值/移除逻辑复用父类 NotifyBegin/End）
	Tags.Reset();
	Tags.AddTag(CTags::Window::MoveCancel);
}
