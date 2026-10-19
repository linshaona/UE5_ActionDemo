// make by linshao

#include "Gameobjects/CWaitStrikeProjectile.h"

#include "Enemy/BTService/CBTService_UpdateTargetInfo.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Net/UnrealNetwork.h"

void ACWaitStrikeProjectile::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority() || bDetonated) return;

	switch (WaitStrikePhase)
	{
	case EWaitStrikePhase::FlyToWaitPoint:
		// 生成点→等待点距离达到即进入悬停（速度清零在 SetWaitStrikePhase 内统一处理；
		// TravelStartLocation 由基类 BeginPlay 记录）
		if (FVector::Dist(TravelStartLocation, GetActorLocation()) >= WaitPointDistance)
		{
			SetWaitStrikePhase(EWaitStrikePhase::Hovering);
		}
		break;

	case EWaitStrikePhase::Hovering:
		HoverElapsedTime += DeltaTime;
		if (HoverElapsedTime >= HoverDuration)
		{
			LaunchStrike();
		}
		break;

	case EWaitStrikePhase::Striking:
	{
		// 到达判定：越过落点（沿突击方向投影 ≤0）或剩余距离不足一帧位移；兜底直飞按固定距离
		const FVector CurrentLocation = GetActorLocation();
		bool bArrived = false;
		if (bHasStrikeTarget)
		{
			const FVector ToTarget = StrikeTargetLocation - CurrentLocation;
			const float RemainingAlong = FVector::DotProduct(ToTarget, StrikeVelocity.GetSafeNormal());
			bArrived = RemainingAlong <= 0.0f || ToTarget.Size() <= StrikeVelocity.Size() * DeltaTime;
		}
		else
		{
			bArrived = FVector::Dist(StrikeTravelStart, CurrentLocation) >= FallbackStrikeDistance;
		}

		if (bArrived)
		{
			FHitResult AirBurstHit;
			AirBurstHit.ImpactPoint = CurrentLocation;
			AirBurstHit.ImpactNormal = -GetActorForwardVector();
			Detonate(AirBurstHit);
		}
		break;
	}
	}
}

// -------------------------------------------------------------
// WaitStrike 悬停锁定突击
// -------------------------------------------------------------

void ACWaitStrikeProjectile::SetWaitStrikePhase(const EWaitStrikePhase NewPhase)
{
	if (WaitStrikePhase == NewPhase) return;
	WaitStrikePhase = NewPhase;

	if (NewPhase == EWaitStrikePhase::Hovering)
	{
		// 演出糖：停住瞬间转向最近可伤目标（"锁人"预兆；不起锁定作用——落点起飞瞬间才定）
		FaceNearestViableTarget();
	}

	// 服务器本地立即应用；客户端经复制 OnRep 镜像（Phase 与 StrikeVelocity 同批变更同批到达）
	ApplyWaitStrikePhase();
}

void ACWaitStrikeProjectile::LaunchStrike()
{
	// 起飞瞬间锁定：共享抽取器 PickTargetStrikeLocation（与爆炸弹 TargetLocation 同一选点公式）——
	// 随机抽取（多发弹各自独立随机 → coop 分摊到各玩家）+ 散布半径内水平随机落点。
	// SourceActor 缺失时取 Instigator 兜底（与爆炸弹自解析一致）。
	AActor* QueryActor = DamageEffectParams.SourceActor.Get();
	if (!QueryActor)
	{
		QueryActor = GetInstigator();
	}

	StrikeTravelStart = GetActorLocation();
	if (QueryActor)
	{
		bool bHasLockTarget = false;
		StrikeTargetLocation = UCBTService_UpdateTargetInfo::PickTargetStrikeLocation(
			QueryActor, StrikeTravelStart, /*bPickNearest=*/false, StrikeScatterRadius,
			bHasLockTarget);
		bHasStrikeTarget = bHasLockTarget;
	}
	else
	{
		StrikeTargetLocation = FVector::ZeroVector;
		bHasStrikeTarget = false;
	}

	FVector StrikeDirection;
	if (bHasStrikeTarget)
	{
		StrikeDirection = (StrikeTargetLocation - StrikeTravelStart).GetSafeNormal();
		if (StrikeDirection.IsNearlyZero())
		{
			// 目标恰在悬停点脚下：沿当前朝向给个短突击位移，落点近似原地空爆
			StrikeDirection = GetActorForwardVector();
			StrikeTargetLocation = StrikeTravelStart + StrikeDirection * 100.0f;
		}
	}
	else
	{
		// 无有效目标兜底：沿当前朝向直飞固定距离后空爆（不空转不卡死）
		StrikeDirection = GetActorForwardVector();
		bHasStrikeTarget = false;
	}

	// 突击速度：区间内随机抽取（防背板节奏）
	const float StrikeSpeed = FMath::FRandRange(StrikeSpeedMin, StrikeSpeedMax);
	StrikeVelocity = StrikeDirection * StrikeSpeed;

	SetWaitStrikePhase(EWaitStrikePhase::Striking);
}

void ACWaitStrikeProjectile::ApplyWaitStrikePhase()
{
	if (!ProjectileMovement) return;

	switch (WaitStrikePhase)
	{
	case EWaitStrikePhase::FlyToWaitPoint:
		break; // 初速由 ctor/BP 配置，无需干预

	case EWaitStrikePhase::Hovering:
		ProjectileMovement->Velocity = FVector::ZeroVector;
		break;

	case EWaitStrikePhase::Striking:
		// MaxSpeed 同步抬升，防止组件把随机抽中的突击速度钳回初速
		ProjectileMovement->MaxSpeed = FMath::Max(ProjectileMovement->MaxSpeed, StrikeVelocity.Size());
		ProjectileMovement->Velocity = StrikeVelocity;
		break;
	}
}

void ACWaitStrikeProjectile::FaceNearestViableTarget()
{
	AActor* SourceActor = DamageEffectParams.SourceActor.Get();
	if (!SourceActor) return;

	// 共享抽取器最近规则（与爆炸弹 TargetLocation 同一选点公式），零散布=精确取目标位置
	bool bHasFacingTarget = false;
	const FVector FacingLocation = UCBTService_UpdateTargetInfo::PickTargetStrikeLocation(
		SourceActor, GetActorLocation(), /*bPickNearest=*/true, /*ScatterRadius=*/0.0f,
		bHasFacingTarget);
	if (!bHasFacingTarget) return;

	const FVector ToTarget = FacingLocation - GetActorLocation();
	if (!ToTarget.IsNearlyZero())
	{
		SetActorRotation(ToTarget.Rotation());
	}
}

void ACWaitStrikeProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// WaitStrike 阶段与突击速度同批变更、同批到达（OnRep 在整包属性应用后统一回调，无先后脏读）
	DOREPLIFETIME(ACWaitStrikeProjectile, WaitStrikePhase);
	DOREPLIFETIME(ACWaitStrikeProjectile, StrikeVelocity);
}

void ACWaitStrikeProjectile::OnRep_WaitStrikePhase()
{
	// 客户端镜像：悬停清零速度、突击套用复制来的速度向量（弹道与服务器严格一致）
	ApplyWaitStrikePhase();
}
