// make by linshao

#include "Notify/CBaseAttackTraceWindow.h"
#include "Components/CCombatComponent.h"
#include "Damage/CCombatDamageLibrary.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Utils/CDebugActor.h"
#include "Utils/CGameFunctionLibrary.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"
#include "GameplayTags/Tags.h"

UCBaseAttackTraceWindow::UCBaseAttackTraceWindow()
{
	HitEventTag = CTags::Event::Combat::Hit;

#if WITH_EDITORONLY_DATA
	NotifyColor = FColor(255, 69, 0, 255);
#endif
}

void UCBaseAttackTraceWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	if (!MeshComp) return;

	AActor* OwnerActor = MeshComp->GetOwner();
	if (!OwnerActor) return;

	UCCombatComponent* CombatComp = OwnerActor->FindComponentByClass<UCCombatComponent>();
	if (!CombatComp) return;

	// 1. 重置该角色独享的扫掠状态
	FWeaponTraceState& TraceState = CombatComp->GetWeaponTraceState();
	TraceState.Reset();

	// 缓存当前挂载对象供扫掠排除（避免每帧重复调用 GetAttachedActors）
	TraceState.CachedIgnoredActors = CombatComp->GetOrCacheAttachedActors();

	// 2. 采集第一帧的采样点坐标
	CalculateCurrentSamplePoints(MeshComp, CombatComp, TraceState.LastFrameSamplePoints);

	// 3. 第一帧立即执行一次检测（应对起手瞬击）
	PerformTrace(MeshComp, CombatComp);

	// 4. 触发普攻刀光拖尾 GameplayCue (持续型)
	if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor))
	{
		FGameplayCueParameters CueParams;
		CueParams.Instigator = OwnerActor;
		ASC->AddGameplayCue(CTags::GameplayCue::Combat::WeaponTrail, CueParams);
	}
}

void UCBaseAttackTraceWindow::NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyTick(MeshComp, Animation, FrameDeltaTime, EventReference);

	if (!MeshComp) return;

	AActor* OwnerActor = MeshComp->GetOwner();
	if (!OwnerActor) return;

	if (UCCombatComponent* CombatComp = OwnerActor->FindComponentByClass<UCCombatComponent>())
	{
		// 每一帧在上一帧位置与当前位置之间拉出扫掠体积
		PerformTrace(MeshComp, CombatComp);
	}
}

void UCBaseAttackTraceWindow::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);

	if (!MeshComp) return;

	AActor* OwnerActor = MeshComp->GetOwner();
	if (!OwnerActor) return;

	// 攻击判定窗口关闭，清空该角色独立的状态
	if (UCCombatComponent* CombatComp = OwnerActor->FindComponentByClass<UCCombatComponent>())
	{
		CombatComp->ResetWeaponTraceState();
	}

	// 移除刀光拖尾 GameplayCue
	if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor))
	{
		ASC->RemoveGameplayCue(CTags::GameplayCue::Combat::WeaponTrail);
	}
}

bool UCBaseAttackTraceWindow::TryGetSocketFromComponent(const USceneComponent* Comp, FName SocketName, FVector& OutPoint) const
{
	if (!Comp || !Comp->DoesSocketExist(SocketName)) return false;

	OutPoint = Comp->GetSocketLocation(SocketName);
	return true;
}

bool UCBaseAttackTraceWindow::TryGetSocketsFromComponent(const USceneComponent* Comp, FVector& OutStart, FVector& OutEnd) const
{
	if (!Comp) return false;

	return TryGetSocketFromComponent(Comp, SocketStart, OutStart)
		&& TryGetSocketFromComponent(Comp, SocketEnd, OutEnd);
}

bool UCBaseAttackTraceWindow::ResolveAttackSockets(USkeletalMeshComponent* MeshComp, UCCombatComponent* CombatComp, FVector& OutStart, FVector& OutEnd) const
{
	// 勾选武器路径：从挂在角色身上的武器 Actor 解析（原玩家行为）
	if (bUseWeaponSockets)
	{
		if (USceneComponent* SocketComp = ResolveWeaponSocketComponent(MeshComp, CombatComp, SocketStart, SocketEnd))
		{
			OutStart = SocketComp->GetSocketLocation(SocketStart);
			OutEnd = SocketComp->GetSocketLocation(SocketEnd);
			return true;
		}
		return false;
	}

	// 默认：网格本体上的 SocketStart / SocketEnd 插槽
	// （空手角色/敌人以骨骼插槽定位打击段；槽名不匹配时静默返回 false，不产生判定）
	return TryGetSocketsFromComponent(MeshComp, OutStart, OutEnd);
}

bool UCBaseAttackTraceWindow::ResolveSingleSocket(USkeletalMeshComponent* MeshComp, UCCombatComponent* CombatComp, FVector& OutPoint) const
{
	// 勾选武器路径：仅校验武器上的 SocketStart 插槽（把 Start 同时传给起止校验）
	if (bUseWeaponSockets)
	{
		if (USceneComponent* SocketComp = ResolveWeaponSocketComponent(MeshComp, CombatComp, SocketStart, SocketStart))
		{
			OutPoint = SocketComp->GetSocketLocation(SocketStart);
			return true;
		}
		return false;
	}

	// 默认：网格本体上的 SocketStart 插槽（单球心沿运动轨迹扫掠）
	return TryGetSocketFromComponent(MeshComp, SocketStart, OutPoint);
}

USceneComponent* UCBaseAttackTraceWindow::ResolveWeaponSocketComponent(USkeletalMeshComponent* MeshComp, UCCombatComponent* CombatComp, FName InSocketStart, FName InSocketEnd) const
{
	if (!MeshComp || !CombatComp) return nullptr;
	return CombatComp->ResolveAndCacheWeaponSocketComponent(WeaponClass, InSocketStart, InSocketEnd);
}

void UCBaseAttackTraceWindow::CalculateCurrentSamplePoints(USkeletalMeshComponent* MeshComp, UCCombatComponent* CombatComp, TArray<FVector>& OutPoints) const
{
	OutPoints.Reset();
	if (!MeshComp || !CombatComp) return;

	// 单插槽模式：仅 SocketStart 一个采样球，忽略 SampleCount，
	// 判定范围 = TraceRadius，轨迹由动画驱动（适配出拳/踢腿的末端轨迹判定）
	if (SocketMode == EAttackTraceSocketMode::Single)
	{
		FVector Point = FVector::ZeroVector;
		if (ResolveSingleSocket(MeshComp, CombatComp, Point))
		{
			OutPoints.Add(Point);
		}
		return;
	}

	FVector StartLoc = FVector::ZeroVector;
	FVector EndLoc = FVector::ZeroVector;

	if (!ResolveAttackSockets(MeshComp, CombatComp, StartLoc, EndLoc))
	{
		return;
	}

	const int32 NumPoints = FMath::Max(2, SampleCount);
	OutPoints.Reserve(NumPoints);

	// 沿刀柄到刀尖按比例线性插值出采样点
	for (int32 i = 0; i < NumPoints; ++i)
	{
		const float Alpha = static_cast<float>(i) / static_cast<float>(NumPoints - 1);
		const FVector SamplePos = FMath::Lerp(StartLoc, EndLoc, Alpha);
		OutPoints.Add(SamplePos);
	}
}

void UCBaseAttackTraceWindow::PerformTrace(USkeletalMeshComponent* MeshComp, UCCombatComponent* CombatComp)
{
	if (!MeshComp || !CombatComp || !MeshComp->GetWorld()) return;

	AActor* OwnerActor = MeshComp->GetOwner();
	if (!OwnerActor) return;

	// 仅权威端（Server）或单机执行判定，避免多端重复计算伤害
	if (!OwnerActor->HasAuthority()) return;

	// 获取角色独享的运行时状态引用
	FWeaponTraceState& TraceState = CombatComp->GetWeaponTraceState();

	// 计算当前帧采样点
	TArray<FVector> CurrentSamplePoints;
	CalculateCurrentSamplePoints(MeshComp, CombatComp, CurrentSamplePoints);

	if (CurrentSamplePoints.IsEmpty()) return;

	if (TraceState.LastFrameSamplePoints.Num() != CurrentSamplePoints.Num())
	{
		TraceState.LastFrameSamplePoints = CurrentSamplePoints;
		return;
	}

	UWorld* World = MeshComp->GetWorld();
	const FCollisionShape SphereShape = FCollisionShape::MakeSphere(TraceRadius);

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(OwnerActor);

	// 复用窗口开始时缓存的挂载 Actor 列表，避免每帧重复分配与查找
	for (const TWeakObjectPtr<AActor>& IgnoredActor : TraceState.CachedIgnoredActors)
	{
		if (AActor* Act = IgnoredActor.Get())
		{
			QueryParams.AddIgnoredActor(Act);
		}
	}

	QueryParams.bTraceComplex = false;
	QueryParams.bReturnPhysicalMaterial = true;

	TArray<FHitResult> CombinedHits;

	// 调试开关与持续时间（自身配置开启 或 ACDebugActor 统一开启）
	const bool bActiveDebug = bDrawDebug || ACDebugActor::IsAttackTraceDebugActive(MeshComp);
	const float ActualDuration = ACDebugActor::GetAttackTraceDebugDuration(MeshComp, DebugDrawDuration);

	// 对每个采样点做上一帧到当前帧的扫掠
	for (int32 i = 0; i < CurrentSamplePoints.Num(); ++i)
	{
		const FVector& PrevPos = TraceState.LastFrameSamplePoints[i];
		const FVector& CurPos = CurrentSamplePoints[i];

		TArray<FHitResult> PointHits;
		World->SweepMultiByChannel(
			PointHits,
			PrevPos,
			CurPos,
			FQuat::Identity,
			TraceChannel,
			SphereShape,
			QueryParams
		);

		CombinedHits.Append(PointHits);

		if (bActiveDebug)
		{
			DrawDebugLine(World, PrevPos, CurPos, FColor::Yellow, false, ActualDuration, 0, 1.5f);
			if (i == CurrentSamplePoints.Num() - 1)
			{
				DrawDebugSphere(World, CurPos, TraceRadius, 8, FColor::Red, false, ActualDuration);
			}
		}
	}

	// 遍历命中结果，去重并派发事件
	for (const FHitResult& Hit : CombinedHits)
	{
		AActor* HitActor = Hit.GetActor();
		if (!HitActor || HitActor == OwnerActor || HitActor->IsAttachedTo(OwnerActor)) continue;

		// 联机队伍过滤：所有 Pawn 胶囊对 ECC_Enemy 扫掠默认 Overlap 返回，协作模式下会扫到队友胶囊，不可伤害目标直接跳过
		if (!UCGameFunctionLibrary::CanDamage(OwnerActor, HitActor)) continue;

		// 跳跃滞空目标受击区缩小：腰部以下 (无敌区) 的接触不计入。
		// 必须放在 HitActors 去重之前，否则无敌区首触会占用名额、吞掉同窗口内后续上半身的有效命中
		if (!UCCombatDamageLibrary::IsInAirborneHurtZone(Cast<ACharacter>(HitActor), Hit.ImpactPoint))
		{
			if (bActiveDebug)
			{
				DrawDebugSphere(World, Hit.ImpactPoint, TraceRadius, 8, FColor::Blue, false, ActualDuration);
			}
			continue;
		}

		// 检查该角色本次攻击是否已经在组件中记录过
		if (TraceState.HitActors.Contains(HitActor)) continue;

		// 加入已命中集合
		TraceState.HitActors.Add(HitActor);

		if (bActiveDebug)
		{
			DrawDebugSphere(World, Hit.ImpactPoint, TraceRadius, 8, FColor::Green, false, ActualDuration + 0.5f);
			// UE_LOG(LogTemp, Display, TEXT("[AttackTrace Hit] %s"), *HitActor->GetName());
		}

		// 将命中数据通过 GameplayEvent 通知给角色的 GAS Ability
		UAbilitySystemComponent* InstigatorASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor);
		if (InstigatorASC)
		{
			FGameplayEventData Payload;
			Payload.EventTag = HitEventTag;
			Payload.Instigator = OwnerActor;
			Payload.Target = HitActor;
			Payload.ContextHandle = InstigatorASC->MakeEffectContext();
			Payload.ContextHandle.AddHitResult(Hit);

			InstigatorASC->HandleGameplayEvent(HitEventTag, &Payload);
		}
	}

	// 更新位置记录供下一帧使用（保存到该角色独享的组件中）
	TraceState.LastFrameSamplePoints = CurrentSamplePoints;
}
