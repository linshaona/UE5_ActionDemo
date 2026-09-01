// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "CLockOnTargetInterface.generated.h"

/**
 * 可被锁定的目标接口
 *
 * 锁定标记挂在目标身上（UWidgetComponent，Screen 空间），由锁定者本地控制显隐，
 * 因此标记只有锁定者自己可见，目标上不需要任何复制状态。
 * 调用方：ACPlayerCharacter::HandleLockedTargetChanged（经 Cast<ICLockOnTargetInterface> 分发）
 */
UINTERFACE(BlueprintType)
class UCLockOnTargetInterface : public UInterface
{
	GENERATED_BODY()
};

class ACTIONDEMO_API ICLockOnTargetInterface
{
	GENERATED_BODY()

public:
	/** 显示/隐藏目标身上的锁定标记 */
	virtual void SetLockOnWidgetVisible(bool bVisible) = 0;

	/** 目标身上的锁定标记当前是否可见 */
	virtual bool IsLockOnWidgetVisible() const = 0;
};
