// make by linshao

#include "Gameobjects/CExplosiveProjectile.h"

#include "Components/CapsuleComponent.h"
#include "Camera/CameraShakeBase.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "NiagaraComponent.h"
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
	// 定距引信需要逐帧状态推进（基类 ACProjectile 默认关 Tick）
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

	// 定距引信：飞行固定距离即空爆（客户端经爆炸表现广播 + 实体销毁看到效果）。
	// 不做目标位置获取——纯发射方向定距（2026-10-22 回退：MiddleExplore 空爆点
	// 不贴角色，恢复 42b6948 引入瞄准语义之前的直射定距行为）；
	// 玩家中途冲脸/撞墙由 Overlap/Hit 回调提前引爆兜底
	if (FusePolicy == EExplosiveFuse::TravelDistance)
	{
		if (FVector::Dist(TravelStartLocation, GetActorLocation()) >= DetonateDistance)
		{
			FHitResult AirBurstHit;
			AirBurstHit.ImpactPoint = GetActorLocation();
			AirBurstHit.ImpactNormal = -GetActorForwardVector();
			Detonate(AirBurstHit);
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

	// 调试可视化：爆风范围球形线框 + 中心点（与爆心 Overlap 收集同半径，直观核对结算范围）
#if ENABLE_DRAW_DEBUG
	if (bDrawBlastDebug)
	{
		DrawDebugSphere(World, BlastCenter, BlastRadius, 24, FColor::Orange, false, BlastDebugDrawDuration, 0, 2.0f);
		DrawDebugPoint(World, BlastCenter, 20.0f, FColor::Red, false, BlastDebugDrawDuration, 0);
	}
#endif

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
		const FVector Scale = (ExplosionVFXReferenceRadius > 1.0f)
			? FVector(FMath::Max(BlastRadius / ExplosionVFXReferenceRadius, 0.1f))
			: FVector(1.0f);
		UNiagaraComponent* SpawnedComp = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			GetWorld(), ExplosionVFX, ExplosionCenter, FRotator::ZeroRotator, Scale, true, true);
		if (SpawnedComp && !ExplosionRadiusParameter.IsNone())
		{
			SpawnedComp->SetVariableFloat(ExplosionRadiusParameter, BlastRadius);
		}
	}

	if (ExplosionSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ExplosionSound, ExplosionCenter, FRotator::ZeroRotator);
	}

	if (ExplosionCameraShake && ExplosionShakeOuterRadius > 0.0f)
	{
		UGameplayStatics::PlayWorldCameraShake(
			this, ExplosionCameraShake, ExplosionCenter,
			FMath::Min(BlastRadius, ExplosionShakeOuterRadius * 0.5f), ExplosionShakeOuterRadius, 1.0f);
	}
}
