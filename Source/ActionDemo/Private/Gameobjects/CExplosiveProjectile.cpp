// make by linshao

#include "Gameobjects/CExplosiveProjectile.h"

#include "Components/CapsuleComponent.h"
#include "Enemy/BTService/CBTService_UpdateTargetInfo.h"
#include "Engine/OverlapResult.h"
#include "NiagaraFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Damage/CCombatDamageLibrary.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Character/CBaseCharacter.h"
#include "Utils/CGameFunctionLibrary.h"
#include "Utils/UCustomDefinition.h"
#include "GameFramework/Character.h"

ACExplosiveProjectile::ACExplosiveProjectile()
{
	// 定距/悬停突击引信需要逐帧状态推进（基类 ACProjectile 默认关 Tick）
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

void ACExplosiveProjectile::BeginPlay()
{
	Super::BeginPlay();

	// TravelDistance 引信的飞行起点
	TravelStartLocation = GetActorLocation();
}

void ACExplosiveProjectile::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority() || bDetonated) return;

	// 定距引信：飞行距离达到即空爆（客户端经爆炸表现广播 + 实体销毁看到效果）
	if (FusePolicy == EExplosiveFuse::TravelDistance)
	{
		if (FVector::Dist(TravelStartLocation, GetActorLocation()) >= DetonateDistance)
		{
			FHitResult AirBurstHit;
			AirBurstHit.ImpactPoint = GetActorLocation();
			AirBurstHit.ImpactNormal = -GetActorForwardVector();
			Detonate(AirBurstHit);
		}
		return;
	}

	// 悬停锁定突击引信：三段状态机（飞向等待点 → 悬停蓄力 → 起飞锁定突击），仅服务器推进
	if (FusePolicy == EExplosiveFuse::WaitStrike)
	{
		switch (WaitStrikePhase)
		{
		case EWaitStrikePhase::FlyToWaitPoint:
			// 生成点→等待点距离达到即进入悬停（速度清零在 SetWaitStrikePhase 内统一处理）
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
}

void ACExplosiveProjectile::OnCapsuleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
                                                  UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
                                                  bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || OtherActor == this) return;

	// 触发预检（与子弹同语义，不做去重登记——触碰目标统一进爆风收集，防双算）：
	// 存活角色 + 非源/附属 + 阵营可伤；队友/尸体/非角色动态物穿过不引爆
	const ACBaseCharacter* TouchedCharacter = Cast<ACBaseCharacter>(OtherActor);
	if (!TouchedCharacter || !TouchedCharacter->GetAlive()) return;
	if (IsActorIgnored(OtherActor)) return;
	if (!UCGameFunctionLibrary::CanDamage(DamageEffectParams.SourceActor.Get(), OtherActor)) return;

	// 两种引信碰到有效目标都在触碰点提前引爆
	if (HasAuthority())
	{
		Detonate(SweepResult);
	}
}

void ACExplosiveProjectile::OnCapsuleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
                                         UPrimitiveComponent* OtherComp, FVector NormalImpulse,
                                         const FHitResult& Hit)
{
	// 撞墙：在撞击点引爆（不撞源的判定与 Detonate 内管线一致，直接引爆）
	if (HasAuthority())
	{
		Detonate(Hit);
	}
}

void ACExplosiveProjectile::ModifyTargetParams(FCDamageEffectParams& Params, AActor* Target)
{
	Super::ModifyTargetParams(Params, Target);

	if (!bDowngradeTierByDistance || !Target) return;

	// 距离降挡：满挡半径内圈保持原挡位，外圈击飞挡位降一档（沿用冲击波语义）
	const float HorizontalDistance = FVector::Dist2D(GetActorLocation(), Target->GetActorLocation());
	if (HorizontalDistance <= FullTierRadius) return;

	switch (Params.KnockupTier)
	{
	case EKnockupTier::Large:
		Params.KnockupTier = EKnockupTier::Medium;
		break;
	case EKnockupTier::Medium:
		Params.KnockupTier = EKnockupTier::Small;
		break;
	case EKnockupTier::Small:
		break;
	}
}

void ACExplosiveProjectile::Detonate(const FHitResult& HitResult)
{
	if (!HasAuthority() || bDetonated) return;
	bDetonated = true;

	UWorld* World = GetWorld();
	if (!World) return;

	const FVector BlastCenter = GetActorLocation();

	// 爆风收集：爆心球形 Overlap（与弹体同通道：Pawn / Enemy / WorldDynamic）
	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams ObjectQuery;
	ObjectQuery.AddObjectTypesToQuery(ECC_Pawn);
	ObjectQuery.AddObjectTypesToQuery(ECC_Enemy);
	ObjectQuery.AddObjectTypesToQuery(ECC_WorldDynamic);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ExplosiveBlast), false);
	QueryParams.AddIgnoredActor(this);
	if (AActor* SourceActor = DamageEffectParams.SourceActor.Get())
	{
		QueryParams.AddIgnoredActor(SourceActor);
	}

	World->OverlapMultiByObjectType(Overlaps, BlastCenter, FQuat::Identity, ObjectQuery,
	                                 FCollisionShape::MakeSphere(BlastRadius), QueryParams);

	// 逐目标过基类判定管线（忽略源/存活/阵营/滞空受击区/去重）——触碰目标同在此列不双算
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (!Target || Target == this) continue;

		// 判定点近似：目标胶囊沿爆心方向的表面点（滞空受击区按接触点过滤）
		FVector TestPoint = BlastCenter;
		if (const ACharacter* TargetCharacter = Cast<ACharacter>(Target))
		{
			const float CapsuleRadius = TargetCharacter->GetCapsuleComponent()
				? TargetCharacter->GetCapsuleComponent()->GetScaledCapsuleRadius()
				: 34.0f;
			const FVector ToTarget = TargetCharacter->GetActorLocation() - BlastCenter;
			TestPoint = ToTarget.SizeSquared() > KINDA_SMALL_NUMBER
				? TargetCharacter->GetActorLocation() - ToTarget.GetSafeNormal() * CapsuleRadius
				: BlastCenter;
		}

		if (!CanSettleDamageTo(Target, TestPoint)) continue;

		// 组装爆风命中（接触点 + 径向外法线）
		FHitResult TargetHit;
		TargetHit.ImpactPoint = TestPoint;
		TargetHit.ImpactNormal = (TestPoint - BlastCenter).GetSafeNormal();
		SettleDamageTo(Target, TargetHit);
	}

	// 爆心整体表现全端广播（逐目标命中特效已在 SettleDamageTo 内经基类广播）
	MulticastExplosionFX(FVector(BlastCenter));

	Destroy();
}

void ACExplosiveProjectile::MulticastExplosionFX_Implementation(FVector_NetQuantize ExplosionCenter)
{
	PlayExplosionFX(FVector(ExplosionCenter));
}

void ACExplosiveProjectile::PlayExplosionFX(const FVector& ExplosionCenter)
{
	if (ExplosionVFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), ExplosionVFX, ExplosionCenter, FRotator::ZeroRotator);
	}

	if (ExplosionSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ExplosionSound, ExplosionCenter, FRotator::ZeroRotator);
	}
}

// -------------------------------------------------------------
// WaitStrike 悬停锁定突击
// -------------------------------------------------------------

void ACExplosiveProjectile::SetWaitStrikePhase(const EWaitStrikePhase NewPhase)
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

void ACExplosiveProjectile::LaunchStrike()
{
	// 起飞瞬间锁定：随机选一个可伤目标（多发弹各自独立随机 → coop 分摊到各玩家），
	// 落点 = 其位置周围散布半径内水平面随机取点（多发弹落点互不相同）
	AActor* LockTarget = nullptr;
	if (AActor* SourceActor = DamageEffectParams.SourceActor.Get())
	{
		const TArray<AActor*> Candidates = UCBTService_UpdateTargetInfo::CollectViableTargets(SourceActor);
		if (Candidates.Num() > 0)
		{
			LockTarget = Candidates[FMath::RandRange(0, Candidates.Num() - 1)];
		}
	}

	StrikeTravelStart = GetActorLocation();
	FVector StrikeDirection;
	if (LockTarget)
	{
		// 平面内均匀散布（半径开方去中心聚簇）
		const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
		const float Radius = StrikeScatterRadius * FMath::Sqrt(FMath::FRand());
		StrikeTargetLocation = LockTarget->GetActorLocation()
			+ FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.0f);
		bHasStrikeTarget = true;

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

void ACExplosiveProjectile::ApplyWaitStrikePhase()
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

void ACExplosiveProjectile::FaceNearestViableTarget()
{
	AActor* SourceActor = DamageEffectParams.SourceActor.Get();
	if (!SourceActor) return;

	// 共享解析器取有效目标列表，取最近者转向（候选少、悬停仅一次调用，开销可忽略）
	const TArray<AActor*> Candidates = UCBTService_UpdateTargetInfo::CollectViableTargets(SourceActor);
	AActor* FacingTarget = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	for (AActor* Candidate : Candidates)
	{
		const float DistSq = FVector::DistSquared(GetActorLocation(), Candidate->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			FacingTarget = Candidate;
		}
	}
	if (!FacingTarget) return;

	const FVector ToTarget = FacingTarget->GetActorLocation() - GetActorLocation();
	if (!ToTarget.IsNearlyZero())
	{
		SetActorRotation(ToTarget.Rotation());
	}
}

void ACExplosiveProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// WaitStrike 阶段与突击速度同批变更、同批到达（OnRep 在整包属性应用后统一回调，无先后脏读）
	DOREPLIFETIME(ACExplosiveProjectile, WaitStrikePhase);
	DOREPLIFETIME(ACExplosiveProjectile, StrikeVelocity);
}

void ACExplosiveProjectile::OnRep_WaitStrikePhase()
{
	// 客户端镜像：悬停清零速度、突击套用复制来的速度向量（弹道与服务器严格一致）
	ApplyWaitStrikePhase();
}
