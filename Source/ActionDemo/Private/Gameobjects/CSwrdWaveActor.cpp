// make by linshao

#include "Gameobjects/CSwrdWaveActor.h"
#include "Components/BoxComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "NiagaraComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystemComponent.h"
#include "GameplayTags/Tags.h"
#include "GameplayEffect.h"
#include "AbilitySystem/CPlayerAttributeSet.h"
#include "Utils/CDebugActor.h"
#include "DrawDebugHelpers.h"

#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
#include "HAL/IConsoleManager.h"

namespace
{
	TAutoConsoleVariable<float> CVarWaveBonusDamage(
		TEXT("ActionDemo.WaveBonusDamage"),
		0.0f,
		TEXT("Bonus base damage per BP_Wave hit. Set to 0 to reset. Run on the authority."),
		ECVF_Cheat);
}
#endif

ACSwrdWaveActor::ACSwrdWaveActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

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

	// -------------------------------------------------------------
	// 基类判定策略配置（剑气历史行为对齐）
	// -------------------------------------------------------------
	// 穿透语义：穿透继续飞行逐目标结算（穿透上限用基类 MaxPierceCount，默认 0=无限）
	HitPolicy = ERemoteHitPolicy::Piercing;
	// 宽体穿波不启用滞空受击区过滤（历史行为：整盒判定）
	bCheckAirborneHurtZone = false;
	// 撞墙不播消散特效（历史行为：ExplodeAndDestroy 的特效曾被刻意禁用）
	bPlayFXOnBlocked = false;
	// 剑气飞行存活上限沿用旧默认（原类内 FlightLifeSpan=2.0，属性已上移基类）
	FlightLifeSpan = 2.0f;
}

void ACSwrdWaveActor::BeginPlay()
{
	Super::BeginPlay();

	// 绑定碰撞与阻挡事件（生命时长与自举在基类 BeginPlay）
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

UPrimitiveComponent* ACSwrdWaveActor::GetDamagePrimitive() const
{
	return BoxComponent;
}

void ACSwrdWaveActor::OnBoxOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
                                   UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
                                   bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || OtherActor == this) return;

	// 判定管线（权威端守卫/忽略源/存活/阵营/去重）与结算全部在基类；
	// 阵营拒绝与去重命中不消耗穿透次数（基类过滤即返回）
	const FVector TestPoint = BoxComponent ? BoxComponent->GetComponentLocation() : GetActorLocation();
	if (!CanSettleDamageTo(OtherActor, TestPoint)) return;

	SettleDamageTo(OtherActor, SweepResult);

	// 穿透判定：不穿透或已达穿透上限由基类销毁（无需穿透时逐目标继续飞行）
	HandlePostHit();
}

void ACSwrdWaveActor::OnHitBlock(UPrimitiveComponent* HitComponent, AActor* OtherActor,
                                 UPrimitiveComponent* OtherComp, FVector NormalImpulse,
                                 const FHitResult& Hit)
{
	// 命中静态几何体 / 墙体直接销毁（bPlayFXOnBlocked=false：不播消散特效，历史行为）
	HandleBlocked(OtherActor, Hit);
}

void ACSwrdWaveActor::ModifyTargetParams(FCDamageEffectParams& Params, AActor* Target)
{
	Super::ModifyTargetParams(Params, Target);

#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	const float BonusDamage = CVarWaveBonusDamage.GetValueOnGameThread();
	if (FMath::IsFinite(BonusDamage) && BonusDamage > 0.0f
		&& GetClass()->GetPathName() == TEXT("/Game/ActionDemo/Gameobject/BP_Wave.BP_Wave_C"))
	{
		Params.BaseDamage += BonusDamage;
	}
#endif
}

void ACSwrdWaveActor::OnDamageSettled(AActor* TargetActor, const FHitResult& HitResult)
{
	// 命中敌人给发起者回能：在权威端 (Server) 为 SourceActor 施加能量回复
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
			else if (EnergyRestoreAmount > 0.0f)
			{
				// 兜底方案：未配置 GE 时，直接通过 ASC 增加 ChargeEnergy 属性值
				const float CurEnergy = SourceASC->GetNumericAttribute(UCPlayerAttributeSet::GetChargeEnergyAttribute());
				const float MaxEnergy = SourceASC->GetNumericAttribute(UCPlayerAttributeSet::GetMaxChargeEnergyAttribute());
				const float EffectiveMax = (MaxEnergy > 0.0f) ? MaxEnergy : 100.0f;
				const float NewEnergy = FMath::Clamp(CurEnergy + EnergyRestoreAmount, 0.0f, EffectiveMax);
				SourceASC->SetNumericAttributeBase(UCPlayerAttributeSet::GetChargeEnergyAttribute(), NewEnergy);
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
}
