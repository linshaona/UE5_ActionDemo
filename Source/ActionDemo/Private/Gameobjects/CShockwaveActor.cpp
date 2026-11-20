// make by linshao

#include "Gameobjects/CShockwaveActor.h"

#include "Components/SceneComponent.h"
#include "Damage/CCombatDamageLibrary.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "Utils/CDebugActor.h"
#include "Utils/CGameFunctionLibrary.h"
#include "DrawDebugHelpers.h"
#include "GameplayTags/Tags.h"

ACShockwaveActor::ACShockwaveActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	// 服务端生成复制到各端；位移不是 Movement 组件驱动的，关闭移动复制（半径走自定义复制）
	bReplicates = true;
	SetReplicateMovement(false);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	NiagaraComponent = CreateDefaultSubobject<UNiagaraComponent>(TEXT("NiagaraComponent"));
	NiagaraComponent->SetupAttachment(RootComponent);
	NiagaraComponent->bAutoActivate = false; // 等 WaveFX 到位后再激活
}

void ACShockwaveActor::BeginPlay()
{
	Super::BeginPlay();

	// 自举：Notify 直出生成时不经 InitializeShockwave，从自身资产默认值组装伤害参数
	// （SourceActor 取 Instigator——由 UCSpawnShockwaveNotify 以蒙太奇拥有者设置）
	if (!bInitialized)
	{
		DamageEffectParams.SourceActor = GetInstigator();
		DamageEffectParams.BaseDamage = BaseDamage;
		DamageEffectParams.ChargeMultiplier = 1.0f;
		DamageEffectParams.PoiseDamage = PoiseDamage;
		DamageEffectParams.HitStopDuration = HitStopDuration;
		DamageEffectParams.HitReaction = HitReactionLevel;
		DamageEffectParams.KnockupTier = KnockupTier;
		DamageEffectParams.DamageEffectClass = DamageEffectClass;
	}

	// 波前状态初始化：环带内沿从 0 起——首帧环带 (0, InitialRadius] 覆盖爆心近旁目标
	PrevRadius = 0.0f;
	CurrentRadius = InitialRadius;
	CurrentSpeed = InitialSpeed;

	// 类默认值或组件子对象携带的波环特效（BP_Shockwave 上配置，双端一致，无需依赖复制）
	if (NiagaraComponent)
	{
		if (WaveFX)
		{
			NiagaraComponent->SetAsset(WaveFX);
			NiagaraComponent->Activate(true);
		}
		else if (NiagaraComponent->GetAsset())
		{
			NiagaraComponent->Activate(true);
		}
	}

	// 冲击波释放音效（复制 Actor 各端出生即本地播，零额外 RPC）
	if (WaveSound && GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySoundAtLocation(this, WaveSound, GetActorLocation());
	}

	// 安全兜底：按最大加速度推导的极限时间之外强制销毁（正常由半径到顶销毁）
	SetLifeSpan(10.0f);
}

void ACShockwaveActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ACShockwaveActor, CurrentRadius);
	DOREPLIFETIME(ACShockwaveActor, WaveFX);
}

void ACShockwaveActor::InitializeShockwave(const FCDamageEffectParams& InDamageParams,
                                           float InInitialRadius, float InInitialSpeed, float InWaveAcceleration,
                                           float InMaxSpeed, float InMaxRadius, float InWaveHalfHeight,
                                           UNiagaraSystem* InWaveFX,
                                           bool bInDowngradeTierByDistance, float InFullTierRadius,
                                           bool bInDrawDebug)
{
	DamageEffectParams = InDamageParams;

	InitialRadius = InInitialRadius;
	InitialSpeed = InInitialSpeed;
	WaveAcceleration = InWaveAcceleration;
	MaxSpeed = InMaxSpeed;
	MaxRadius = InMaxRadius;
	WaveHalfHeight = InWaveHalfHeight;
	bDowngradeTierByDistance = bInDowngradeTierByDistance;
	FullTierRadius = InFullTierRadius;
	bDrawDebug = bInDrawDebug;
	bInitialized = true;

	// 特效（复制属性，客户端经 OnRep_WaveFX 挂载）
	if (InWaveFX)
	{
		WaveFX = InWaveFX;
		OnRep_WaveFX();
	}
}

void ACShockwaveActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UpdateWaveVisuals();

	// 扩散推进与伤害结算仅权威端
	if (HasAuthority())
	{
		AdvanceWave(DeltaTime);
	}
}

void ACShockwaveActor::AdvanceWave(float DeltaTime)
{
	if (DeltaTime <= 0.0f) return;

	// 1. 半径推进：v += a·dt（封顶）；R += v·dt
	CurrentSpeed = (MaxSpeed > 0.0f)
		? FMath::Min(CurrentSpeed + WaveAcceleration * DeltaTime, MaxSpeed)
		: CurrentSpeed + WaveAcceleration * DeltaTime;

	const float NewRadius = CurrentRadius + CurrentSpeed * DeltaTime;
	const FVector WaveCenter = GetActorLocation();

	UWorld* World = GetWorld();
	if (!World) return;

	// 2. 球形 Overlap 收集波前范围内的候选（半径 R_cur，环带由距离过滤收口）
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);
	if (AActor* SourceActor = DamageEffectParams.SourceActor.Get())
	{
		QueryParams.AddIgnoredActor(SourceActor);
	}

	World->OverlapMultiByObjectType(
		Overlaps,
		WaveCenter,
		FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(NewRadius),
		QueryParams);

	// 3. 过滤出环带内的新目标（水平距离 + 高度窗 + 队伍 + 去重 + 遮挡）
	AActor* SourceActor = DamageEffectParams.SourceActor.Get();
	const bool bActiveDebug = bDrawDebug || ACDebugActor::IsAttackTraceDebugActive(GetRootComponent());
	const float ActualDuration = DebugDrawDuration;

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (!Target || !Cast<ACharacter>(Target)) continue;
		if (Target == SourceActor) continue;
		if (HitActors.Contains(Target)) continue;

		// 地面环：按 2D 水平距离取环带 (PrevRadius, NewRadius]
		const float HorizontalDist = FVector::Dist2D(Target->GetActorLocation(), WaveCenter);
		if (HorizontalDist <= PrevRadius || HorizontalDist > NewRadius) continue;

		// 高度窗：跳太高躲过波头
		if (FMath::Abs(Target->GetActorLocation().Z - WaveCenter.Z) > WaveHalfHeight) continue;

		// 联机队伍过滤（协作模式队友免伤）
		if (!UCGameFunctionLibrary::CanDamage(SourceActor, Target)) continue;

		// 遮挡：波不穿墙
		if (IsOccluded(WaveCenter, Target)) continue;

		HitActors.Add(Target);
		ApplyDamageToTarget(Target, HorizontalDist);

		if (bActiveDebug && World)
		{
			DrawDebugSphere(World, Target->GetActorLocation(), 25.0f, 8, FColor::Green, false, ActualDuration + 0.5f);
		}
	}

	// 4. 推进状态（复制驱动客户端表现）
	PrevRadius = CurrentRadius;
	CurrentRadius = NewRadius;

	// 5. 到达最大半径消散
	if (CurrentRadius >= MaxRadius)
	{
		Destroy();
	}
}

void ACShockwaveActor::ApplyDamageToTarget(AActor* Target, float HorizontalDistance)
{
	if (!Target) return;

	FCDamageEffectParams TargetParams = DamageEffectParams;
	TargetParams.TargetActor = Target;

	// 环带判定无碰撞点：ImpactPoint 取目标位置、法线取波心径向
	FHitResult Hit;
	Hit.ImpactPoint = Target->GetActorLocation();
	Hit.ImpactNormal = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal();
	Hit.HitObjectHandle = FActorInstanceHandle(Target);
	TargetParams.HitResult = Hit;

	// 距离降挡：外圈击飞挡位降一档（沿用 Blast 语义）
	if (bDowngradeTierByDistance && HorizontalDistance > FullTierRadius)
	{
		TargetParams.KnockupTier = (TargetParams.KnockupTier == EKnockupTier::Large)
			? EKnockupTier::Medium
			: EKnockupTier::Small;
	}

	UCCombatDamageLibrary::ApplyDamageEffect(TargetParams);
}

bool ACShockwaveActor::IsOccluded(const FVector& WaveCenter, AActor* Target) const
{
	UWorld* World = GetWorld();
	if (!World || !Target) return false;

	FCollisionQueryParams QueryParams(TEXT("ShockwaveLOS"), false);
	QueryParams.AddIgnoredActor(this);
	QueryParams.AddIgnoredActor(Target);
	if (AActor* SourceActor = DamageEffectParams.SourceActor.Get())
	{
		QueryParams.AddIgnoredActor(SourceActor);
	}

	FHitResult Hit;
	World->LineTraceSingleByChannel(
		Hit,
		WaveCenter,
		Target->GetActorLocation(),
		OcclusionChannel,
		QueryParams);

	return Hit.bBlockingHit;
}

void ACShockwaveActor::UpdateWaveVisuals()
{
	// Niagara 半径参数 / 缩放
	if (NiagaraComponent && NiagaraComponent->IsActive())
	{
		if (!WaveRadiusParameter.IsNone())
		{
			NiagaraComponent->SetVariableFloat(WaveRadiusParameter, CurrentRadius);
		}
		if (VFXReferenceRadius > 1.0f)
		{
			NiagaraComponent->SetWorldScale3D(FVector(FMath::Max(CurrentRadius / VFXReferenceRadius, 0.01f)));
		}
	}

	// 调试环（自身开启 或 ACDebugActor 统一开启）
	const bool bActiveDebug = bDrawDebug || ACDebugActor::IsAttackTraceDebugActive(GetRootComponent());
	if (bActiveDebug && CurrentRadius > 0.0f)
	{
		if (UWorld* World = GetWorld())
		{
			DrawDebugCircle(World, GetActorLocation(), CurrentRadius, 48, DebugRingColor,
				false, DebugDrawDuration, 0, 2.0f, FVector(1, 0, 0), FVector(0, 1, 0), false);
		}
	}
}

void ACShockwaveActor::OnRep_CurrentRadius()
{
	UpdateWaveVisuals();
}

void ACShockwaveActor::OnRep_WaveFX()
{
	if (NiagaraComponent && WaveFX)
	{
		NiagaraComponent->SetAsset(WaveFX);
		NiagaraComponent->Activate(true);
	}
}
