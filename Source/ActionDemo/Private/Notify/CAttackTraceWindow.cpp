// make by linshao

#include "Notify/CAttackTraceWindow.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"
#include "GameplayTags/Tags.h"

UCAttackTraceWindow::UCAttackTraceWindow()
{
	HitEventTag = CTags::Event::Combat::Hit;

#if WITH_EDITORONLY_DATA
	NotifyColor = FColor(255, 69, 0, 255);
#endif
}

void UCAttackTraceWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	if (!MeshComp) return;

	// 1. 清空命中去重列表与采样点
	HitActors.Reset();
	LastFrameSamplePoints.Reset();

	// 2. 采集第一帧的采样点坐标
	CalculateCurrentSamplePoints(MeshComp, LastFrameSamplePoints);

	// 3. 第一帧立即执行一次检测（应对起手瞬击）
	PerformTrace(MeshComp);
}

void UCAttackTraceWindow::NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyTick(MeshComp, Animation, FrameDeltaTime, EventReference);

	if (!MeshComp) return;

	// 每一帧在上一帧位置与当前位置之间拉出扫掠体积
	PerformTrace(MeshComp);
}

void UCAttackTraceWindow::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);

	// 攻击判定窗口关闭，清空列表
	HitActors.Reset();
	LastFrameSamplePoints.Reset();
}

bool UCAttackTraceWindow::TryGetSocketsFromComponent(const USceneComponent* Comp, FVector& OutStart, FVector& OutEnd) const
{
	if (!Comp) return false;

	if (Comp->DoesSocketExist(SocketStart) && Comp->DoesSocketExist(SocketEnd))
	{
		OutStart = Comp->GetSocketLocation(SocketStart);
		OutEnd = Comp->GetSocketLocation(SocketEnd);
		return true;
	}
	return false;
}

bool UCAttackTraceWindow::ResolveWeaponSockets(USkeletalMeshComponent* MeshComp, FVector& OutStart, FVector& OutEnd) const
{
	if (!MeshComp) return false;

	// -------------------------------------------------------------------------
	// 模式 1: 角色自身骨骼 (CharacterMesh)
	// -------------------------------------------------------------------------
	if (WeaponSource == ETraceWeaponSource::CharacterMesh)
	{
		return TryGetSocketsFromComponent(MeshComp, OutStart, OutEnd);
	}

	AActor* OwnerActor = MeshComp->GetOwner();
	if (!OwnerActor) return false;

	// 获取角色身上的所有挂载 Actor 与子组件
	TArray<AActor*> AttachedActors;
	OwnerActor->GetAttachedActors(AttachedActors);

	// -------------------------------------------------------------------------
	// 模式 2: 按角色挂接插槽指定 (AttachedSocket)
	// -------------------------------------------------------------------------
	if (WeaponSource == ETraceWeaponSource::AttachedSocket)
	{
		for (AActor* AttachedActor : AttachedActors)
		{
			if (!AttachedActor) continue;
			if (USceneComponent* RootComp = AttachedActor->GetRootComponent())
			{
				if (RootComp->GetAttachSocketName() == AttachedSocketName)
				{
					if (TryGetSocketsFromComponent(RootComp, OutStart, OutEnd)) return true;

					TArray<USceneComponent*> Children;
					AttachedActor->GetComponents<USceneComponent>(Children);
					for (USceneComponent* Child : Children)
					{
						if (TryGetSocketsFromComponent(Child, OutStart, OutEnd)) return true;
					}
				}
			}
		}

		// 检查挂在 MeshComp 上的子组件
		for (USceneComponent* Child : MeshComp->GetAttachChildren())
		{
			if (Child && Child->GetAttachSocketName() == AttachedSocketName)
			{
				if (TryGetSocketsFromComponent(Child, OutStart, OutEnd)) return true;
			}
		}
		return false;
	}

	// -------------------------------------------------------------------------
	// 模式 3: 按组件 Tag 指定 (ComponentTag)
	// -------------------------------------------------------------------------
	if (WeaponSource == ETraceWeaponSource::ComponentTag)
	{
		// 优先检索挂载 Actor 内所有组件
		for (AActor* AttachedActor : AttachedActors)
		{
			if (!AttachedActor) continue;
			TArray<USceneComponent*> Children;
			AttachedActor->GetComponents<USceneComponent>(Children);
			for (USceneComponent* Child : Children)
			{
				if (Child && Child->ComponentHasTag(TargetComponentTag))
				{
					if (TryGetSocketsFromComponent(Child, OutStart, OutEnd)) return true;
				}
			}
		}

		// 检索角色自身的组件
		TArray<USceneComponent*> OwnerComps;
		OwnerActor->GetComponents<USceneComponent>(OwnerComps);
		for (USceneComponent* Comp : OwnerComps)
		{
			if (Comp && Comp->ComponentHasTag(TargetComponentTag))
			{
				if (TryGetSocketsFromComponent(Comp, OutStart, OutEnd)) return true;
			}
		}
		return false;
	}

	// -------------------------------------------------------------------------
	// 模式 4: 按武器类型指定 (WeaponClass)
	// -------------------------------------------------------------------------
	if (WeaponSource == ETraceWeaponSource::WeaponClass && TargetWeaponClass)
	{
		for (AActor* AttachedActor : AttachedActors)
		{
			if (AttachedActor && AttachedActor->IsA(TargetWeaponClass))
			{
				if (TryGetSocketsFromComponent(AttachedActor->GetRootComponent(), OutStart, OutEnd)) return true;

				TArray<USceneComponent*> Children;
				AttachedActor->GetComponents<USceneComponent>(Children);
				for (USceneComponent* Child : Children)
				{
					if (TryGetSocketsFromComponent(Child, OutStart, OutEnd)) return true;
				}
			}
		}
		return false;
	}

	// -------------------------------------------------------------------------
	// 模式 5: 自动检索 (AutoDetect)
	// -------------------------------------------------------------------------
	if (WeaponSource == ETraceWeaponSource::AutoDetect)
	{
		// 1) 检索所有 AttachedActors
		for (AActor* AttachedActor : AttachedActors)
		{
			if (!AttachedActor) continue;
			if (TryGetSocketsFromComponent(AttachedActor->GetRootComponent(), OutStart, OutEnd)) return true;

			TArray<USceneComponent*> Children;
			AttachedActor->GetComponents<USceneComponent>(Children);
			for (USceneComponent* Child : Children)
			{
				if (TryGetSocketsFromComponent(Child, OutStart, OutEnd)) return true;
			}
		}

		// 2) 检索 Mesh 附加子组件
		for (USceneComponent* Child : MeshComp->GetAttachChildren())
		{
			if (TryGetSocketsFromComponent(Child, OutStart, OutEnd)) return true;
		}

		// 3) 回退到角色骨骼自身
		return TryGetSocketsFromComponent(MeshComp, OutStart, OutEnd);
	}

	return false;
}

void UCAttackTraceWindow::CalculateCurrentSamplePoints(USkeletalMeshComponent* MeshComp, TArray<FVector>& OutPoints) const
{
	OutPoints.Reset();
	if (!MeshComp) return;

	FVector StartLoc = FVector::ZeroVector;
	FVector EndLoc = FVector::ZeroVector;

	if (!ResolveWeaponSockets(MeshComp, StartLoc, EndLoc))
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

void UCAttackTraceWindow::PerformTrace(USkeletalMeshComponent* MeshComp)
{
	if (!MeshComp || !MeshComp->GetWorld()) return;

	AActor* OwnerActor = MeshComp->GetOwner();
	if (!OwnerActor) return;

	// 仅权威端（Server）或单机执行判定，避免多端重复计算伤害
	if (!OwnerActor->HasAuthority()) return;

	// 计算当前帧采样点
	TArray<FVector> CurrentSamplePoints;
	CalculateCurrentSamplePoints(MeshComp, CurrentSamplePoints);

	if (CurrentSamplePoints.IsEmpty()) return;

	if (LastFrameSamplePoints.Num() != CurrentSamplePoints.Num())
	{
		LastFrameSamplePoints = CurrentSamplePoints;
		return;
	}

	UWorld* World = MeshComp->GetWorld();
	const FCollisionShape SphereShape = FCollisionShape::MakeSphere(TraceRadius);

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(OwnerActor);
	QueryParams.bTraceComplex = false;
	QueryParams.bReturnPhysicalMaterial = true;

	TArray<FHitResult> CombinedHits;

	// 对每个采样点做上一帧到当前帧的扫掠
	for (int32 i = 0; i < CurrentSamplePoints.Num(); ++i)
	{
		const FVector& PrevPos = LastFrameSamplePoints[i];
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

		if (bDrawDebug)
		{
			DrawDebugLine(World, PrevPos, CurPos, FColor::Yellow, false, DebugDrawDuration, 0, 1.5f);
			if (i == CurrentSamplePoints.Num() - 1)
			{
				DrawDebugSphere(World, CurPos, TraceRadius, 8, FColor::Red, false, DebugDrawDuration);
			}
		}
	}

	// 遍历命中结果，去重并派发事件
	for (const FHitResult& Hit : CombinedHits)
	{
		AActor* HitActor = Hit.GetActor();
		if (!HitActor || HitActor == OwnerActor) continue;

		// 检查是否已经在本次攻击中命中过该 Actor
		if (HitActors.Contains(HitActor)) continue;

		// 加入已命中集合
		HitActors.Add(HitActor);

		if (bDrawDebug)
		{
			DrawDebugPoint(World, Hit.ImpactPoint, 15.0f, FColor::Green, false, DebugDrawDuration + 0.5f);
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

	// 更新位置记录供下一帧使用
	LastFrameSamplePoints = CurrentSamplePoints;
}
