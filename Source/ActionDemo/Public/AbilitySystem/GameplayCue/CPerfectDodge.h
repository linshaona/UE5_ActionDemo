// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "CPerfectDodge.generated.h"

/**
 * 完美闪避表现 GameplayCue Notify (全端同步跳转蒙太奇至 P_ Section，执行慢动作/顿帧与视听反馈)
 * 响应标签: GameplayCue.Combat.PerfectDodge
 */
UCLASS()
class ACTIONDEMO_API UCPerfectDodge : public UGameplayCueNotify_Static
{
	GENERATED_BODY()

public:
	UCPerfectDodge();

	/**
	 * 当 GameplayCue 被执行时调用 (在所有客户端本地与服务器触发)
	 */
	virtual bool OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;
};
