// make by linshao

#include "Gameobjects/CProjectile.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Damage/CCombatDamageLibrary.h"
#include "Character/CBaseCharacter.h"
#include "Utils/CGameFunctionLibrary.h"
#include "Utils/UCustomDefinition.h"

ACProjectile::ACProjectile()
{
	PrimaryActorTick.bCanEverTick = false;

	bReplicates = true;

	// 1. 球形碰撞体（RootComponent）：角色与动态物 Overlap，静态几何阻挡
	CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphere"));
	CollisionSphere->InitSphereRadius(15.0f);
	CollisionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CollisionSphere->SetCollisionObjectType(ECC_WorldDynamic);
	CollisionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	CollisionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	CollisionSphere->SetCollisionResponseToChannel(ECC_Enemy, ECR_Overlap);
	CollisionSphere->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	CollisionSphere->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	CollisionSphere->SetGenerateOverlapEvents(true);
	RootComponent = CollisionSphere;

	// 2. 弹体网格（纯外观，不参与碰撞）
	ProjectileMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ProjectileMesh"));
	ProjectileMesh->SetupAttachment(RootComponent);
	ProjectileMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// 3. 弹道拖尾特效组件
	TrailNiagaraComponent = CreateDefaultSubobject<UNiagaraComponent>(TEXT("TrailNiagara"));
	TrailNiagaraComponent->SetupAttachment(RootComponent);
	TrailNiagaraComponent->bAutoActivate = true;

	// 4. 飞行动力学组件（直线飞行，朝向跟随速度；弹道参数蓝图可调）
	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->UpdatedComponent = CollisionSphere;
	ProjectileMovement->InitialSpeed = 1800.0f;
	ProjectileMovement->MaxSpeed = 1800.0f;
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->bShouldBounce = false;
	ProjectileMovement->ProjectileGravityScale = 0.0f;
}

void ACProjectile::BeginPlay()
{
	Super::BeginPlay();

	// 设定投射物最大生存时长
	if (FlightLifeSpan > 0.0f)
	{
		SetLifeSpan(FlightLifeSpan);
	}

	// 绑定碰撞与阻挡事件
	if (CollisionSphere)
	{
		CollisionSphere->OnComponentBeginOverlap.AddDynamic(this, &ACProjectile::OnSphereBeginOverlap);
		CollisionSphere->OnComponentHit.AddDynamic(this, &ACProjectile::OnSphereHit);

		if (AActor* InstigatorActor = GetInstigator())
		{
			CollisionSphere->IgnoreActorWhenMoving(InstigatorActor, true);
		}
	}
}

void ACProjectile::InitializeProjectile(const FCDamageEffectParams& InParams)
{
	DamageEffectParams = InParams;

	if (InParams.SourceActor.IsValid())
	{
		AActor* SourceActor = InParams.SourceActor.Get();
		SetInstigator(Cast<APawn>(SourceActor));

		if (CollisionSphere)
		{
			CollisionSphere->IgnoreActorWhenMoving(SourceActor, true);

			// 忽略发起者身上挂载的武器等 Actor
			TArray<AActor*> AttachedActors;
			SourceActor->GetAttachedActors(AttachedActors);
			for (AActor* Attached : AttachedActors)
			{
				CollisionSphere->IgnoreActorWhenMoving(Attached, true);
			}
		}
	}
}

void ACProjectile::OnSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
                                        UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
                                        bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || OtherActor == this) return;

	// 仅在权威端（服务器 / 单机）进行伤害结算，避免客户端重复结算
	if (!HasAuthority()) return;

	// 忽略伤害发起者自身及其附属 Actor
	AActor* SourceActor = DamageEffectParams.SourceActor.Get();
	if (OtherActor == SourceActor || OtherActor == GetInstigator()) return;
	if (SourceActor && OtherActor->IsAttachedTo(SourceActor)) return;

	// 仅对存活角色结算伤害（排除物理道具等非角色动态物，单机模式下 CanDamage 对任意目标放行）
	const ACBaseCharacter* TargetCharacter = Cast<ACBaseCharacter>(OtherActor);
	if (!TargetCharacter || !TargetCharacter->GetAlive()) return;

	// 联机队伍过滤：协作模式不伤友军，PvP 仅跨队可伤
	if (!UCGameFunctionLibrary::CanDamage(SourceActor, OtherActor)) return;

	// 跳跃滞空目标受击区缩小：弹体撞在腰部以下 (无敌区) 时直接穿过，不引爆、不消耗弹体。
	// Overlap 的 SweepResult 不保证带命中点，统一用弹体球心判定
	if (!UCCombatDamageLibrary::IsInAirborneHurtZone(Cast<ACharacter>(OtherActor),
		CollisionSphere ? CollisionSphere->GetComponentLocation() : GetActorLocation()))
	{
		return;
	}

	ApplyDamageAndDestroy(OtherActor, SweepResult);
}

void ACProjectile::OnSphereHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
                               UPrimitiveComponent* OtherComp, FVector NormalImpulse,
                               const FHitResult& Hit)
{
	if (!HasAuthority()) return;

	// 忽略自身与发起者
	AActor* SourceActor = DamageEffectParams.SourceActor.Get();
	if (OtherActor == SourceActor || OtherActor == GetInstigator()) return;

	// 撞墙/撞地：不结算伤害，播命中特效后销毁
	PlayImpactFX(Hit);
	Destroy();
}

void ACProjectile::ApplyDamageAndDestroy(AActor* TargetActor, const FHitResult& HitResult)
{
	if (TargetActor)
	{
		// 组装碰撞命中结果（Overlap 的 SweepResult 可能不含命中点，兜底用弹体当前位置）
		FHitResult Hit = HitResult;
		if (!Hit.bBlockingHit)
		{
			Hit.ImpactPoint = CollisionSphere ? CollisionSphere->GetComponentLocation() : GetActorLocation();
			Hit.ImpactNormal = -GetActorForwardVector();
			Hit.HitObjectHandle = FActorInstanceHandle(TargetActor);
		}

		// 组装完整的伤害参数包并分发给统一的伤害库
		FCDamageEffectParams TargetParams = DamageEffectParams;
		TargetParams.TargetActor = TargetActor;
		TargetParams.HitResult = Hit;

		UCCombatDamageLibrary::ApplyDamageEffect(TargetParams);

		PlayImpactFX(Hit);
	}

	Destroy();
}

void ACProjectile::PlayImpactFX(const FHitResult& HitResult)
{
	const FVector HitPoint = HitResult.ImpactPoint.IsZero() ? GetActorLocation() : FVector(HitResult.ImpactPoint);

	if (HitImpactVFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			GetWorld(),
			HitImpactVFX,
			HitPoint,
			HitResult.ImpactNormal.IsZero() ? (-GetActorForwardVector()).Rotation() : HitResult.ImpactNormal.Rotation()
		);
	}

	if (HitImpactSound)
	{
		UGameplayStatics::PlaySoundAtLocation(
			this,
			HitImpactSound,
			HitPoint,
			FRotator::ZeroRotator
		);
	}
}
