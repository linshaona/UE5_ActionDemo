// make by linshao

#include "Gameobjects/CProjectile.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "NiagaraComponent.h"
#include "Utils/UCustomDefinition.h"

ACProjectile::ACProjectile()
{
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

	// 绑定碰撞与阻挡事件（生命时长与自举在基类 BeginPlay）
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

UPrimitiveComponent* ACProjectile::GetDamagePrimitive() const
{
	return CollisionSphere;
}

void ACProjectile::OnSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
                                        UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
                                        bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || OtherActor == this) return;

	// 判定管线（权威端守卫/忽略源/存活/阵营/滞空受击区/去重）与结算全部在基类
	const FVector TestPoint = CollisionSphere ? CollisionSphere->GetComponentLocation() : GetActorLocation();
	if (!CanSettleDamageTo(OtherActor, TestPoint)) return;

	SettleDamageTo(OtherActor, SweepResult);
	HandlePostHit();
}

void ACProjectile::OnSphereHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
                              UPrimitiveComponent* OtherComp, FVector NormalImpulse,
                              const FHitResult& Hit)
{
	// 撞墙/撞地：基类销毁（播命中表现后销毁）
	HandleBlocked(OtherActor, Hit);
}
