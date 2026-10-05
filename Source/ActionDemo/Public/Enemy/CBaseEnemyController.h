// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "CBaseEnemyController.generated.h"

struct FAIStimulus;
struct FNavLocation;
class UAISenseConfig_Sight;
class ACPatrolZone;

UCLASS()
class ACTIONDEMO_API ACBaseEnemyController : public AAIController
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	ACBaseEnemyController();

	/** 巡逻随机点：指认了 PatrolZone 时在区域内采样，否则以 HomeLocation 为圆心的可达随机点
	 *  （SearchRadius 仅圆形兜底用）——UCBTService_RandomLocation 调用 */
	bool GetRandomPatrolPoint(float SearchRadius, struct FNavLocation& OutPoint) const;

	/** 受控 Pawn 相对巡逻锚的越界距离（区域内为 0：Zone 量到包围盒，未指认量到出生点）——leash 判定 */
	float GetPatrolOvershootDistance() const;

	/** 巡逻锚点（区域包围盒中心或出生点）：回家分支的移动目标（UCBTService_PatrolLeashMonitor 写入黑板） */
	UFUNCTION(BlueprintPure, Category = "AI|Patrol")
	FVector GetPatrolAnchor() const;

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	virtual void OnPossess(APawn* InPawn) override;

protected:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI|Perception")
	TObjectPtr<UAIPerceptionComponent> AIPerceptionComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI|Perception")
	TObjectPtr<UAISenseConfig_Sight> SightConfig;

	/** 巡逻区域体积（关卡里逐实例指认；未指认时回退为出生点圆形随机） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Patrol")
	TObjectPtr<ACPatrolZone> PatrolZone;

	/** 巡逻锚点兜底：OnPossess 记录的出生位置（未指认 PatrolZone 时生效） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI|Patrol", Transient)
	FVector HomeLocation = FVector::ZeroVector;

	UFUNCTION()
	void OnTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus);
};
