// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "CBTService_DashLockLocation.generated.h"

/**
 * 突进锁点快照服务（挂在突进分支上，如 Crunch BT 两处 Dashing sequence）：
 * - OnBecomeRelevant：黑板 DashLockLocation 键为空（零向量）时，把当前目标位置快照写入——
 *   同一决策窗口内分支反复进入不再重新快照，多段突进冲同一点（不逐段重瞄最近玩家）；
 * - OnCeaseRelevant：清键（零向量=无锁约定），分支退出即锁点失效，下次进分支重新快照。
 * 消费方 UCEnemyDashAttack（bUseBlackboardDashLockLocation 开启）激活时直读该键解算突进方向。
 */
UCLASS()
class ACTIONDEMO_API UCBTService_DashLockLocation : public UBTService
{
	GENERATED_BODY()

public:
	UCBTService_DashLockLocation();

protected:
	virtual void OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

public:
	/** 写入的锁点黑板键名（Vector，零向量=无锁） */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FName LockLocationKeyName = TEXT("DashLockLocation");

	/** 快照来源黑板键名（Object：突进目标，通常 TargetActor） */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FName SourceActorKeyName = TEXT("TargetActor");
};
