// make by linshao

#include "Gameobjects/CSwrdWaveActor.h"
#include "Components/BoxComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Damage/CCombatDamageLibrary.h"
#include "Utils/CDebugActor.h"
#include "Utils/CGameFunctionLibrary.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystemComponent.h"
#include "GameplayTags/Tags.h"
#include "GameplayEffect.h"
#include "AbilitySystem/CPlayerAttributeSet.h"

ACSwrdWaveActor::ACSwrdWaveActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	bReplicates = true;

	// 1. 创建超宽扁平剑气碰撞盒 (贴合新月弧形剑气)
	BoxComponent = CreateDefaultSubobject<UBoxComponent>(TEXT("BoxCollision"));
	BoxComponent->InitBoxExtent(FVector(20.0f, 110.0f, 35.0f));
	BoxComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	BoxComponent->SetCollisionObjectType(ECC_WorldDynamic);
	BoxComponent->SetCollisionResponseToAllChannels(ECR_Ignore);
	BoxComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	BoxComponent->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	BoxComponent->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	BoxComponent->SetCollisionResponseToChannel(ECC_Enemy, ECR_Overlap);
	BoxComponent->SetGenerateOverlapEvents(true);
	RootComponent = BoxComponent;

	// 2. 创建高品质刀光 Niagara 特效组件
	NiagaraComponent = CreateDefaultSubobject<UNiagaraComponent>(TEXT("NiagaraComponent"));
	NiagaraComponent->SetupAttachment(RootComponent);
	NiagaraComponent->bAutoActivate = true;

	// 3. 创建飞行动力学组件 (零重力高速直线飞行)
	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->UpdatedComponent = BoxComponent;
	ProjectileMovement->InitialSpeed = 2200.0f;
	ProjectileMovement->MaxSpeed = 2500.0f;
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->bShouldBounce = false;
	ProjectileMovement->ProjectileGravityScale = 0.0f; // 零重力，沿发射方向直线推进
}

void ACSwrdWaveActor::BeginPlay()
{
	Super::BeginPlay();

	// 设定剑气最大生存时长
	if (FlightLifeSpan > 0.0f)
	{
		SetLifeSpan(FlightLifeSpan);
	}

	// 绑定碰撞与阻挡事件
	if (BoxComponent)
	{
		BoxComponent->OnComponentBeginOverlap.AddDynamic(this, &ACSwrdWaveActor::OnBoxOverlap);
		BoxComponent->OnComponentHit.AddDynamic(this, &ACSwrdWaveActor::OnHitBlock);

		if (AActor* InstigatorActor = GetInstigator())
		{
			BoxComponent->IgnoreActorWhenMoving(InstigatorActor, true);
		}
	}
}

void ACSwrdWaveActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 实时绘制剑气碰撞盒线框与朝向箭头 (自身开启 或 ACDebugActor 统一开启)
	const bool bActiveDebug = bDrawDebug || ACDebugActor::IsSwordWaveDebugActive(this);
	if (bActiveDebug && BoxComponent && GetWorld())
	{
		const FVector BoxLoc = BoxComponent->GetComponentLocation();
		const FVector BoxExtent = BoxComponent->GetScaledBoxExtent();
		const FQuat BoxQuat = BoxComponent->GetComponentQuat();

		// 绘制碰撞包围盒轮廓
		DrawDebugBox(GetWorld(), BoxLoc, BoxExtent, BoxQuat, DebugBoxColor, false, -1.0f, 0, 1.5f);

		// 绘制剑气前进朝向线
		const FVector ForwardVector = BoxComponent->GetForwardVector();
		DrawDebugDirectionalArrow(GetWorld(), BoxLoc, BoxLoc + ForwardVector * 70.0f, 15.0f, DebugBoxColor, false, -1.0f, 0, 1.5f);
	}
}

void ACSwrdWaveActor::InitializeSwordWave(const FCDamageEffectParams& InParams)
{
	DamageEffectParams = InParams;

	if (InParams.SourceActor.IsValid())
	{
		AActor* SourceActor = InParams.SourceActor.Get();
		SetInstigator(Cast<APawn>(SourceActor));

		if (BoxComponent)
		{
			BoxComponent->IgnoreActorWhenMoving(SourceActor, true);

			// 忽略发起者身上挂载的武器等 Actor
			TArray<AActor*> AttachedActors;
			SourceActor->GetAttachedActors(AttachedActors);
			for (AActor* Attached : AttachedActors)
			{
				BoxComponent->IgnoreActorWhenMoving(Attached, true);
			}
		}
	}
}

void ACSwrdWaveActor::OnBoxOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
                                   UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
                                   bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || OtherActor == this) return;

	// 仅在权威端（服务器 / 单机）进行伤害结算与命中判定，避免客户端重复结算
	if (!HasAuthority()) return;

	// 忽略伤害发起者自身及其附属 Actor
	AActor* SourceActor = DamageEffectParams.SourceActor.Get();
	if (OtherActor == SourceActor || OtherActor == GetInstigator()) return;
	if (SourceActor && OtherActor->IsAttachedTo(SourceActor)) return;

	// 联机队伍过滤：剑气碰撞盒对 ECC_Pawn 同样 Overlap，协作模式下队友不可被计入命中
	// （提前返回：不消耗穿透次数，也不给发起者错误地累积回能）
	if (!UCGameFunctionLibrary::CanDamage(SourceActor, OtherActor)) return;

	// 命中去重：如果本发剑气此前已经命中过该 Actor，跳过防止一发剑气多帧重复造成多次伤害
	if (HitActors.Contains(OtherActor)) return;

	HitActors.Add(OtherActor);

	// 组装碰撞命中结果
	FHitResult Hit = SweepResult;
	if (!Hit.bBlockingHit)
	{
		Hit.ImpactPoint = BoxComponent ? BoxComponent->GetComponentLocation() : GetActorLocation();
		Hit.ImpactNormal = -GetActorForwardVector();
		Hit.HitObjectHandle = FActorInstanceHandle(OtherActor);
	}

	// 触发通用 GAS 伤害流程与打击反馈
	ApplyDamageToTarget(OtherActor, Hit);

	CurrentPierceCount++;

	// 穿透判定：如果不穿透或已达到最大穿透次数限制，执行爆炸销毁
	if (!bIsPiercing || (MaxPierceCount > 0 && CurrentPierceCount >= MaxPierceCount))
	{
		ExplodeAndDestroy(Hit);
	}
}

void ACSwrdWaveActor::OnHitBlock(UPrimitiveComponent* HitComponent, AActor* OtherActor,
                                 UPrimitiveComponent* OtherComp, FVector NormalImpulse,
                                 const FHitResult& Hit)
{
	if (!HasAuthority()) return;

	// 忽略自身与发起者
	AActor* SourceActor = DamageEffectParams.SourceActor.Get();
	if (OtherActor == SourceActor || OtherActor == GetInstigator()) return;

	// 命中静态几何体 / 墙体直接爆炸销毁
	ExplodeAndDestroy(Hit);
}



void ACSwrdWaveActor::ApplyDamageToTarget(AActor* TargetActor, const FHitResult& HitResult)
{
	if (!TargetActor) return;

	// 组装完整的伤害参数包并分发给统一的伤害库
	FCDamageEffectParams TargetParams = DamageEffectParams;
	TargetParams.TargetActor = TargetActor;
	TargetParams.HitResult = HitResult;

	UCCombatDamageLibrary::ApplyDamageEffect(TargetParams);

	// 命中敌人给发起者回能：在权威端 (Server) 为 SourceActor 施加能量回复
	if (HasAuthority() && EnergyRestoreAmount > 0.0f)
	{
		if (AActor* SourceActor = DamageEffectParams.SourceActor.Get())
		{
			if (UAbilitySystemComponent* SourceASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(SourceActor))
			{
				if (EnergyRestoreGEClass)
				{
					FGameplayEffectContextHandle ContextHandle = SourceASC->MakeEffectContext();
					ContextHandle.AddInstigator(SourceActor, this);
					ContextHandle.AddHitResult(HitResult);

					FGameplayEffectSpecHandle SpecHandle = SourceASC->MakeOutgoingSpec(
						EnergyRestoreGEClass,
						1.0f,
						ContextHandle
					);

					if (SpecHandle.IsValid())
					{
						// 通过 SetByCaller 动态注入回能数值
						SpecHandle.Data->SetSetByCallerMagnitude(CTags::Data::Damage::Base, EnergyRestoreAmount);
						SourceASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
					}
				}
				else
				{
					// 兜底方案：未配置 GE 时，直接通过 ASC 增加 ChargeEnergy 属性值
					const float CurEnergy = SourceASC->GetNumericAttribute(UCPlayerAttributeSet::GetChargeEnergyAttribute());
					const float MaxEnergy = SourceASC->GetNumericAttribute(UCPlayerAttributeSet::GetMaxChargeEnergyAttribute());
					const float EffectiveMax = (MaxEnergy > 0.0f) ? MaxEnergy : 100.0f;
					const float NewEnergy = FMath::Clamp(CurEnergy + EnergyRestoreAmount, 0.0f, EffectiveMax);
					SourceASC->SetNumericAttributeBase(UCPlayerAttributeSet::GetChargeEnergyAttribute(), NewEnergy);

					// UE_LOG(LogTemp, Log, TEXT("[SwordWave] Hit Target %s! Restored Energy to %s: +%.1f (%.1f -> %.1f)"),
					//	*GetNameSafe(TargetActor), *GetNameSafe(SourceActor), EnergyRestoreAmount, CurEnergy, NewEner gy);
				}
			}
		}
	}

	// 绘制命中调试点 (自身开启 或 ACDebugActor 统一开启)
	const FVector HitPoint = FVector(HitResult.ImpactPoint);
	const bool bActiveDebug = bDrawDebug || ACDebugActor::IsSwordWaveDebugActive(this);
	if (bActiveDebug && GetWorld())
	{
		DrawDebugSphere(GetWorld(), HitPoint, 25.0f, 12, DebugHitColor, false, DebugHitDuration, 0, 2.0f);
	}

	// 播放命中粒子特效与音效
	if (HitImpactVFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			GetWorld(),
			HitImpactVFX,
			HitPoint,
			HitResult.ImpactNormal.Rotation()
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

void ACSwrdWaveActor::ExplodeAndDestroy(const FHitResult& HitResult)
{
	/*if (HitImpactVFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			GetWorld(),
			HitImpactVFX,
			HitResult.ImpactPoint.IsZero() ? GetActorLocation() : HitResult.ImpactPoint,
			HitResult.ImpactNormal.IsZero() ? (-GetActorForwardVector()).Rotation() : HitResult.ImpactNormal.Rotation()
		);
	}*/

	/*if (HitImpactSound)
	{
		UGameplayStatics::PlaySoundAtLocation(
			this,
			HitImpactSound,
			HitResult.ImpactPoint.IsZero() ? GetActorLocation() : HitResult.ImpactPoint
		);
	}*/

	Destroy();
}
