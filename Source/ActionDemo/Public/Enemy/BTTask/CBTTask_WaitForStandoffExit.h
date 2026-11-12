// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Tasks/BTTask_BlackboardBase.h"
#include "CBTTask_WaitForStandoffExit.generated.h"

/** 对峙主任务：计时结束或当前目标在退出半径内时完成。 */
UCLASS()
class ACTIONDEMO_API UCBTTask_WaitForStandoffExit : public UBTTask_BlackboardBase
{
	GENERATED_BODY()

public:
	UCBTTask_WaitForStandoffExit();

protected:
	virtual uint16 GetInstanceMemorySize() const override;
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

	/** 本轮对峙允许持续的最长时间。 */
	UPROPERTY(EditAnywhere, Category = "Standoff", meta = (ClampMin = "0.0", ForceUnits = "s"))
	float Duration = 2.0f;

	/** 以 Boss 为圆心的水平半径，包含圆周。 */
	UPROPERTY(EditAnywhere, Category = "Standoff", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float ExitRadius = 400.0f;

private:
	EBTNodeResult::Type CheckExit(const UBehaviorTreeComponent& OwnerComp, float RemainingTime) const;
};
