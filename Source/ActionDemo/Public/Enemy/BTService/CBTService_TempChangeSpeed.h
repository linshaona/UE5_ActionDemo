// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "CBTService_TempChangeSpeed.generated.h"

/** 分支激活期间临时覆盖行走速度（可加速也可减速），退出或被打断时恢复进入前速度。 */
UCLASS()
class ACTIONDEMO_API UCBTService_TempChangeSpeed : public UBTService
{
	GENERATED_BODY()

public:
	UCBTService_TempChangeSpeed();

protected:
	virtual uint16 GetInstanceMemorySize() const override;
	virtual void InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const override;
	virtual void CleanupMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryClear::Type CleanupType) const override;
	virtual void OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

	/** 激活期间临时生效的最大行走速度（cm/s），离开分支后恢复进入前原值。 */
	UPROPERTY(EditAnywhere, Category = "Speed", meta = (ClampMin = "0.0", ForceUnits = "cm/s"))
	float TargetSpeed = 220.0f;
};
