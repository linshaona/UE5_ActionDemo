// make by linshao

#include "Gameobjects/CWaitStrikeProjectile.h"

#include "Enemy/BTService/CBTService_UpdateKeyInfo.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"

ACWaitStrikeProjectile::ACWaitStrikeProjectile()
{
	HoverNiagaraComponent = CreateDefaultSubobject<UNiagaraComponent>(TEXT("HoverNiagara"));
	HoverNiagaraComponent->SetupAttachment(RootComponent);
	HoverNiagaraComponent->bAutoActivate = false;
}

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

	// 服务器本地立即应用；客户端经复制 OnRep 镜像（Phase 与 StrikeVelocity 同批变更同批到达）
	ApplyWaitStrikePhase();
}

void ACWaitStrikeProjectile::LaunchStrike()
{
	// 起飞瞬间锁定：共享抽取器 PickTargetStrikeLocation——
	// 随机抽取（多发弹各自独立随机 → coop 分摊到各玩家）+ 散布半径内水平随机落点。
	// SourceActor 缺失时取 Instigator 兜底。
	AActor* QueryActor = DamageEffectParams.SourceActor.Get();
	if (!QueryActor)
	{
		QueryActor = GetInstigator();
	}

	StrikeTravelStart = GetActorLocation();
	if (QueryActor)
	{
		bool bHasLockTarget = false;
			StrikeTargetLocation = UCBTService_UpdateKeyInfo::PickTargetStrikeLocation(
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
		// 各端本地转向最近可伤目标（"锁人"预兆演出）并激活悬停粒子
		FaceNearestViableTarget();
		if (HoverNiagaraComponent && HoverNiagaraComponent->GetAsset())
		{
			HoverNiagaraComponent->Activate(true);
		}
		break;

	case EWaitStrikePhase::Striking:
		if (HoverNiagaraComponent && HoverNiagaraComponent->IsActive())
		{
			HoverNiagaraComponent->Deactivate();
		}
		// MaxSpeed 同步抬升，防止组件把随机抽中的突击速度钳回初速
		ProjectileMovement->MaxSpeed = FMath::Max(ProjectileMovement->MaxSpeed, StrikeVelocity.Size());
		ProjectileMovement->Velocity = StrikeVelocity;
		if (!StrikeVelocity.IsNearlyZero())
		{
			SetActorRotation(StrikeVelocity.Rotation());
		}
		if (StrikeLaunchVFX)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				GetWorld(), StrikeLaunchVFX, GetActorLocation(), GetActorRotation());
		}
		if (StrikeLaunchSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, StrikeLaunchSound, GetActorLocation());
		}
		break;
	}
}

void ACWaitStrikeProjectile::FaceNearestViableTarget()
{
	AActor* SourceActor = DamageEffectParams.SourceActor.Get();
	if (!SourceActor)
	{
		SourceActor = GetInstigator();
	}
	if (!SourceActor) return;

	// 共享抽取器最近规则，零散布=精确取目标位置
	bool bHasFacingTarget = false;
		const FVector FacingLocation = UCBTService_UpdateKeyInfo::PickTargetStrikeLocation(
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
