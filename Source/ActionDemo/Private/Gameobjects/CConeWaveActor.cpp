// make by linshao

#include "Gameobjects/CConeWaveActor.h"

#include "Components/SceneComponent.h"
#include "NiagaraComponent.h"
#include "Net/UnrealNetwork.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Utils/UCustomDefinition.h"
#include "Utils/CDebugActor.h"
#include "DrawDebugHelpers.h"

ACConeWaveActor::ACConeWaveActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	// 服务器生成复制到各端；波前位置由 RootComponent 位移复制驱动（无 Movement 组件）
	bReplicates = true;
	SetReplicateMovement(true);

	// 1. 纯逻辑锚点（同 ACShockwaveActor：无碰撞体，判定/撞墙全走查询射线）
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// 2. 波体特效组件（可选，BP 配置资产；半径参数由 UpdateWaveVisuals 驱动）
	WaveNiagaraComponent = CreateDefaultSubobject<UNiagaraComponent>(TEXT("WaveNiagara"));
	WaveNiagaraComponent->SetupAttachment(RootComponent);
	WaveNiagaraComponent->bAutoActivate = true;

	// -------------------------------------------------------------
	// 基类判定策略配置（锥形推进波语义）
	// -------------------------------------------------------------
	// 沿锥扫过区域逐目标结算：穿透语义（每个目标只结算一次，走完全程消散）
	HitPolicy = ERemoteHitPolicy::Piercing;
	// 宽体锥扫不启用滞空受击区过滤（整锥判定，高度窗由锥形过滤承担）
	bCheckAirborneHurtZone = false;
	// 撞墙消散播命中表现
	bPlayFXOnBlocked = true;
	// 存活上限兜底（正常由 MaxTravelDistance 到顶销毁）
	FlightLifeSpan = 5.0f;
}

void ACConeWaveActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// 锥大端半径走自定义复制（波前位置走 RootComponent 移动复制）
	DOREPLIFETIME(ACConeWaveActor, CurrentRadius);
}

void ACConeWaveActor::BeginPlay()
{
	Super::BeginPlay();

	// 推进/扩张状态初始化（客户端经复制收敛到服务器值）
	CurrentSpeed = InitialSpeed;
	TraveledDistance = 0.0f;
	CurrentRadius = ConeStartRadius;

	// 锥顶与锥轴锚定生成时刻（Actor 旋转由 Notify 的 SpawnRotation 决定——
	// 配了 SpawnSocketName 时取插座世界朝向，锥沿插座方向发射）
	ConeOrigin = GetActorLocation();
	ConeForward = GetActorForwardVector();
}

void ACConeWaveActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UpdateWaveVisuals();
	DrawConeDebug();

	// 推进与结算仅权威端（客户端由位移/半径复制跟随表现）
	if (!HasAuthority()) return;
	if (DeltaTime <= 0.0f) return;

	// 0. 撞墙前瞻：推进方向被静态几何挡住即消散（锥轴线检测，替代物理碰撞体）
	{
		FHitResult WallHit;
		if (IsWallBlocked(WallHit))
		{
			WallHit.ImpactPoint = WallHit.bBlockingHit
				? WallHit.ImpactPoint
				: (ConeOrigin + ConeForward * TraveledDistance);
			WallHit.ImpactNormal = WallHit.bBlockingHit ? WallHit.ImpactNormal : -ConeForward;
			HandleBlocked(WallHit.GetActor(), WallHit);
			return;
		}
	}

	// 1. 速度推进：v += a·dt（封顶）；位移 = v·dt（无碰撞体，直接平移）
	CurrentSpeed = (MaxSpeed > 0.0f)
		? FMath::Min(CurrentSpeed + AdvanceAcceleration * DeltaTime, MaxSpeed)
		: CurrentSpeed + AdvanceAcceleration * DeltaTime;

	const float Step = CurrentSpeed * DeltaTime;
	AddActorWorldOffset(ConeForward * Step, false);

	// 2. 锥大端半径随推进距离张开（与速度无关 → 形状恒为锥，斜率 ConeSpreadRate）
	TraveledDistance += Step;
	CurrentRadius = ConeRadiusAt(TraveledDistance);

	// 3. 本帧锥内目标收集与结算
	CollectAndSettleTargets();

	// 4. 累计距离到顶消散
	if (TraveledDistance >= MaxTravelDistance)
	{
		Destroy();
	}
}

float ACConeWaveActor::ConeRadiusAt(float AxialDistance) const
{
	const float Radius = ConeStartRadius + ConeSpreadRate * FMath::Max(AxialDistance, 0.0f);
	return (ConeMaxRadius > 0.0f) ? FMath::Min(Radius, ConeMaxRadius) : Radius;
}

void ACConeWaveActor::CollectAndSettleTargets()
{
	UWorld* World = GetWorld();
	if (!World) return;

	// 1. 外接球收集（锥长 L、大端半径 R：中心取锥中点、半径 L/2 + R + 裕量）粗筛 ECC_Pawn
	const float L = TraveledDistance;
	const FVector ConeMid = ConeOrigin + ConeForward * (L * 0.5f);
	const float QueryRadius = L * 0.5f + CurrentRadius + 50.0f;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);
	if (AActor* SourceActor = DamageEffectParams.SourceActor.Get())
	{
		QueryParams.AddIgnoredActor(SourceActor);
	}

	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(
		Overlaps,
		ConeMid,
		FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(QueryRadius),
		QueryParams);

	// 2. 锥内精确过滤 → 基类管线 → 结算（去重在基类 HitActors，旧目标每帧重复收集无副作用）
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (!Target || Target == this) continue;

		if (!IsTargetInsideCone(Target)) continue;

		// 基类管线：权威端守卫/忽略源/存活/阵营/去重（TestPoint 用目标位置，同冲击波语义）
		const FVector TargetLocation = Target->GetActorLocation();
		if (!CanSettleDamageTo(Target, TargetLocation)) continue;

		// 锥查询无碰撞点：ImpactPoint 取目标位置、法线取径向（锥轴指向目标）
		const FVector Rel = TargetLocation - ConeOrigin;
		const float AxialDist = Rel | ConeForward;
		FHitResult Hit;
		Hit.ImpactPoint = TargetLocation;
		Hit.ImpactNormal = (Rel - ConeForward * AxialDist).GetSafeNormal();
		if (Hit.ImpactNormal.IsNearlyZero())
		{
			Hit.ImpactNormal = -ConeForward;
		}
		Hit.HitObjectHandle = FActorInstanceHandle(Target);

		SettleDamageTo(Target, Hit);
		HandlePostHit();
	}
}

bool ACConeWaveActor::IsTargetInsideCone(AActor* Target) const
{
	if (!Target) return false;

	const FVector Rel = Target->GetActorLocation() - ConeOrigin;
	const float AxialDist = Rel | ConeForward;

	// 轴向窗：[−锥顶容差, 当前推进前沿]（前沿之外波还没扫到）
	if (AxialDist < -ConeStartRadius || AxialDist > TraveledDistance + ConeStartRadius) return false;

	// 高度窗：目标相对锥顶 |ΔZ| 超出免伤（跳太高躲过波头）
	if (FMath::Abs(Rel.Z) > WaveHalfHeight) return false;

	// 径向锥测试：目标所在轴向位置处的锥半径
	const FVector RadialVec = Rel - ConeForward * AxialDist;
	if (RadialVec.Size() > ConeRadiusAt(AxialDist)) return false;

	// 遮挡：锥顶→目标被静态几何挡住免伤（波不穿墙）
	if (IsOccluded(Target)) return false;

	return true;
}

bool ACConeWaveActor::IsOccluded(AActor* Target) const
{
	UWorld* World = GetWorld();
	if (!World || !Target) return false;

	FCollisionQueryParams QueryParams(TEXT("ConeWaveLOS"), false);
	QueryParams.AddIgnoredActor(this);
	QueryParams.AddIgnoredActor(Target);
	if (AActor* SourceActor = DamageEffectParams.SourceActor.Get())
	{
		QueryParams.AddIgnoredActor(SourceActor);
	}

	// 从锥顶略抬高处打向目标（贴地射线会误判地面为遮挡）
	const FVector Start = ConeOrigin + FVector(0.0f, 0.0f, 30.0f);
	FHitResult Hit;
	World->LineTraceSingleByChannel(Hit, Start, Target->GetActorLocation(), OcclusionChannel, QueryParams);

	return Hit.bBlockingHit;
}

void ACConeWaveActor::UpdateWaveVisuals()
{
	// Niagara 半径参数 / 缩放（驱动锥前缘宽度表现）
	if (WaveNiagaraComponent && WaveNiagaraComponent->IsActive())
	{
		if (!WaveRadiusParameter.IsNone())
		{
			WaveNiagaraComponent->SetVariableFloat(WaveRadiusParameter, CurrentRadius);
		}
		if (VFXReferenceRadius > 1.0f)
		{
			WaveNiagaraComponent->SetWorldScale3D(FVector(FMath::Max(CurrentRadius / VFXReferenceRadius, 0.01f)));
		}
	}
}

void ACConeWaveActor::DrawConeDebug()
{
	const bool bActiveDebug = bDrawDebug || ACDebugActor::IsAttackTraceDebugActive(GetRootComponent());
	if (!bActiveDebug) return;

	UWorld* World = GetWorld();
	if (!World) return;

	// 大端圆环（当前推进前沿处的锥截面；圆平面垂直于锥轴 → 平面基取 Right/Up）
	const FVector WaveFront = ConeOrigin + ConeForward * TraveledDistance;
	const FVector Right = (ConeForward ^ FVector::UpVector).GetSafeNormal();
	const FVector PlaneUp = (Right ^ ConeForward).GetSafeNormal();
	DrawDebugCircle(World, WaveFront, FMath::Max(CurrentRadius, 1.0f), 32, DebugColor,
		false, DebugDrawDuration, 0, 1.5f, Right, PlaneUp, false);

	// 侧边线：锥顶 → 大端圆环四方向边缘（勾勒锥轮廓）
	const FVector EdgeDirs[4] = { Right, -Right, FVector::UpVector, -FVector::UpVector };
	for (const FVector& Dir : EdgeDirs)
	{
		DrawDebugLine(World, ConeOrigin, WaveFront + Dir * CurrentRadius, DebugColor, false, DebugDrawDuration, 0, 1.5f);
	}

	// 锥轴（推进方向）
	DrawDebugDirectionalArrow(World, ConeOrigin, WaveFront, 10.0f, DebugColor, false, DebugDrawDuration, 0, 1.5f);
}

bool ACConeWaveActor::IsWallBlocked(FHitResult& OutHit) const
{
	UWorld* World = GetWorld();
	if (!World) return false;

	// 锥轴前瞻射线：从锥顶抬高处打到推进前沿外 60cm（贴地射线会误判地面，抬 30cm）；
	// 只查静态几何（ObjectType WorldStatic）——玩家/其他 Pawn 挡道不算撞墙（他们走锥判定结算）
	FCollisionQueryParams QueryParams(TEXT("ConeWaveWall"), false);
	QueryParams.AddIgnoredActor(this);

	const FVector Start = ConeOrigin + FVector(0.0f, 0.0f, 30.0f);
	const FVector End = Start + ConeForward * (TraveledDistance + 60.0f);

	World->LineTraceSingleByObjectType(OutHit, Start, End,
		FCollisionObjectQueryParams(ECC_WorldStatic), QueryParams);

	// 调试：撞墙点画红线
	if (OutHit.bBlockingHit && (bDrawDebug || ACDebugActor::IsAttackTraceDebugActive(GetRootComponent())))
	{
		DrawDebugLine(World, Start, End, FColor::Red, false, DebugDrawDuration, 0, 1.5f);
	}

	return OutHit.bBlockingHit;
}

void ACConeWaveActor::OnRep_CurrentRadius()
{
	UpdateWaveVisuals();
}
