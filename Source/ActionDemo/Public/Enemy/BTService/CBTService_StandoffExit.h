// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "CBTService_StandoffExit.generated.h"

/**
 * 对峙退出判定服务：挂载在对峙走位分支上逐帧检测，
 * 当对峙时长达到 Duration 或目标进入 Boss 水平 ExitRadius 内（含圆周）时，
 * 将黑板 IsStandoff 置为 false（配合外层 IsStandoff == true [Aborts Self] 装饰器立即退出对峙）。
 */
UCLASS()
class ACTIONDEMO_API UCBTService_StandoffExit : public UBTService
{
	GENERATED_BODY()

public:
	UCBTService_StandoffExit();

	virtual FString GetStaticDescription() const override;

protected:
	virtual uint16 GetInstanceMemorySize() const override;
	virtual void InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const override;
	virtual void CleanupMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryClear::Type CleanupType) const override;
	virtual void OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual void OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

	/** 目标 Actor 读入的黑板键（Object） */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector TargetActorKey;

	/** 对峙状态写出的黑板键（Bool；满足退出条件时置为 false） */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector IsStandoffKey;

	/** 本轮对峙允许持续的最长时间（s；<= 0 时不限时，仅按距离退出） */
	UPROPERTY(EditAnywhere, Category = "Standoff", meta = (ClampMin = "0.0", ForceUnits = "s"))
	float Duration = 2.0f;

	/** 以 Boss 为圆心的水平退出半径（cm，含圆周；<= 0 时不按距离退出） */
	UPROPERTY(EditAnywhere, Category = "Standoff", meta = (ClampMin = "0.0", ForceUnits = "cm"))
	float ExitRadius = 400.0f;
};
