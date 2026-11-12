// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "CBTService_StandoffSpeed.generated.h"

/** 对峙分支激活时限制行走速度，退出时恢复进入前的上限。 */
UCLASS()
class ACTIONDEMO_API UCBTService_StandoffSpeed : public UBTService
{
	GENERATED_BODY()

public:
	UCBTService_StandoffSpeed();

protected:
	virtual uint16 GetInstanceMemorySize() const override;
	virtual void InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const override;
	virtual void CleanupMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryClear::Type CleanupType) const override;
	virtual void OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

	/** 对峙速度上限。角色原有的速度上限更低时，沿用原值。 */
	UPROPERTY(EditAnywhere, Category = "Standoff", meta = (ClampMin = "0.0", ForceUnits = "cm/s"))
	float StandoffSpeed = 220.0f;
};
