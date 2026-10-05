// make by linshao


#include "Enemy/CBaseEnemyController.h"

#include "Perception/AIPerceptionComponent.h"
#include "Perception/AIPerceptionTypes.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Enemy/CPatrolZone.h"
#include "NavigationSystem.h"


// Sets default values
ACBaseEnemyController::ACBaseEnemyController()
{
	// 关闭默认 Tick 以节约性能（AI 行为通常由行为树/感知委托驱动）
	PrimaryActorTick.bCanEverTick = false;

	// 1. 创建 Perception 组件并注册给 AAIController 基类
	AIPerceptionComp = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("AIPerceptionComponent"));
	SetPerceptionComponent(*AIPerceptionComp);

	// 2. 创建视觉感知配置
	SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));
	SightConfig->SightRadius = 1500.f;
	SightConfig->LoseSightRadius = 1800.f;
	SightConfig->PeripheralVisionAngleDegrees = 90.f;
	SightConfig->SetMaxAge(2.f);
	SightConfig->AutoSuccessRangeFromLastSeenLocation = 500.f;

	// 3. 探测阵营配置（中立/敌方/友方均开启）
	SightConfig->DetectionByAffiliation.bDetectEnemies = true;
	SightConfig->DetectionByAffiliation.bDetectFriendlies = true;
	SightConfig->DetectionByAffiliation.bDetectNeutrals = true;

	// 4. 配置感知并设置主导感官
	AIPerceptionComp->ConfigureSense(*SightConfig);
	AIPerceptionComp->SetDominantSense(SightConfig->GetSenseImplementation());
}

// Called when the game starts or when spawned
void ACBaseEnemyController::BeginPlay()
{
	Super::BeginPlay();

	if (AIPerceptionComp)
	{
		AIPerceptionComp->OnTargetPerceptionUpdated.AddUniqueDynamic(
			this,
			&ThisClass::OnTargetPerceptionUpdated);
	}
}

void ACBaseEnemyController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// 巡逻兜底锚点：未指认 PatrolZone 时以出生位置为圆心做圆形随机
	if (InPawn)
	{
		HomeLocation = InPawn->GetActorLocation();
	}
	// 如果后续要运行行为树 (BehaviorTree)，在此处调用 RunBehaviorTree(BTAsset);
}

bool ACBaseEnemyController::GetRandomPatrolPoint(float SearchRadius, FNavLocation& OutPoint) const
{
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!NavSys)
	{
		return false;
	}

	// 指认了巡逻区域：区域内随机采样；否则出生点圆形可达随机兜底
	if (PatrolZone)
	{
		return PatrolZone->GetRandomNavigablePoint(NavSys, OutPoint);
	}

	return NavSys->GetRandomReachablePointInRadius(HomeLocation, SearchRadius, OutPoint);
}

float ACBaseEnemyController::GetPatrolOvershootDistance() const
{
	const APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn)
	{
		return 0.0f;
	}

	if (PatrolZone)
	{
		return PatrolZone->GetDistanceOutside(ControlledPawn->GetActorLocation());
	}

	return FVector::Dist(ControlledPawn->GetActorLocation(), HomeLocation);
}

FVector ACBaseEnemyController::GetPatrolAnchor() const
{
	if (PatrolZone)
	{
		const FBox ZoneBounds = PatrolZone->GetComponentsBoundingBox(true);
		if (ZoneBounds.IsValid)
		{
			return ZoneBounds.GetCenter();
		}
	}

	return HomeLocation;
}

void ACBaseEnemyController::OnTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus)
{
	if (!Actor)
		return;

	const bool bSensed = Stimulus.WasSuccessfullySensed();

	// UE_LOG(LogTemp, Warning,
	// 	TEXT("Perception: %s  Sensed: %s"),
	// 	*Actor->GetName(),
	// 	bSensed ? TEXT("TRUE") : TEXT("FALSE"));
}

