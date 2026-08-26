// make by linshao

#include "AbilitySystem/GameplayCue/CGC_WeaponTrail.h"

#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"

UCGC_WeaponTrail::UCGC_WeaponTrail()
{
	// GameplayCue 标签不在此处硬编码，统一由 GC_WeaponTrail 蓝图内赋值 (与 GC_Combat_HitReact 同一套模式)
}

AActor* UCGC_WeaponTrail::ResolveWeaponActor_Implementation(AActor* TargetActor) const
{
	if (!TargetActor)
	{
		return nullptr;
	}

	// 从角色身上挂载的 Actor 中查找指定类型的武器 (与 ANS_AttackTraceWindow 的查找逻辑一致)
	TArray<AActor*> AttachedActors;
	TargetActor->GetAttachedActors(AttachedActors);

	for (AActor* AttachedActor : AttachedActors)
	{
		if (!AttachedActor)
		{
			continue;
		}

		if (WeaponActorClass && !AttachedActor->IsA(WeaponActorClass))
		{
			continue;
		}

		return AttachedActor;
	}

	return nullptr;
}

bool UCGC_WeaponTrail::WhileActive_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	if (!TrailVFX)
	{
		UE_LOG(LogTemp, Warning, TEXT("[GC_WeaponTrail] TrailVFX 未配置，跳过拖尾生成！请在 GC_WeaponTrail 蓝图默认值中指定 Niagara 资产。"));
		return false;
	}

	ACharacter* TargetCharacter = Cast<ACharacter>(MyTarget);
	if (!TargetCharacter)
	{
		return false;
	}

	// 优先挂到武器 Actor 上 (跟随刀身运动)，找不到时退化为挂角色骨骼网格体
	// 若配置了 AttachSocketName (如刀尖 End)：在武器的各组件中定位持有该 Socket 的组件再挂载
	// (Socket 定义在武器网格资产上，通常位于 weaponMesh 而非裸 Root)；仅在窗口开始时执行一次，无逐帧开销
	AActor* WeaponActor = ResolveWeaponActor(TargetCharacter);
	USceneComponent* AttachParent = nullptr;
	if (WeaponActor)
	{
		if (!AttachSocketName.IsNone())
		{
			TInlineComponentArray<USceneComponent*> SceneComponents;
			WeaponActor->GetComponents<USceneComponent>(SceneComponents);

			for (USceneComponent* Component : SceneComponents)
			{
				if (Component && Component->DoesSocketExist(AttachSocketName))
				{
					AttachParent = Component;
					break;
				}
			}
		}

		if (!AttachParent)
		{
			AttachParent = WeaponActor->GetRootComponent();
		}
	}

	if (!AttachParent && TargetCharacter->GetMesh())
	{
		AttachParent = TargetCharacter->GetMesh();
	}

	if (!AttachParent)
	{
		UE_LOG(LogTemp, Warning, TEXT("[GC_WeaponTrail] 目标 %s 身上找不到可用挂载组件 (武器/网格体)！"), *GetNameSafe(MyTarget));
		return false;
	}

	// 窗口重叠保护：若上一段攻击的拖尾仍在发射中，直接复用，不再重复生成第二个组件
	TInlineComponentArray<UNiagaraComponent*> ExistingComponents;
	if (AActor* AttachOwner = AttachParent->GetOwner())
	{
		AttachOwner->GetComponents<UNiagaraComponent>(ExistingComponents);
	}
	for (UNiagaraComponent* Existing : ExistingComponents)
	{
		if (Existing && Existing->CreationMethod == EComponentCreationMethod::Instance &&
			Existing->IsActive() && Existing->GetAsset() == TrailVFX)
		{
			return true;
		}
	}

	UNiagaraComponent* TrailComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(
		TrailVFX,
		AttachParent,
		AttachSocketName,
		LocationOffset,
		RotationOffset,
		EAttachLocation::SnapToTarget,
		true                 // bAutoDestroy: 系统完成后自动销毁组件 (bAutoActivate 默认 true, 挂载即播放)
	);

	if (!TrailComponent)
	{
		UE_LOG(LogTemp, Warning, TEXT("[GC_WeaponTrail] SpawnSystemAttached 失败！"));
		return false;
	}

	// 应用整体缩放
	if (!FMath::IsNearlyEqual(TrailScale, 1.0f))
	{
		TrailComponent->SetWorldScale3D(FVector(TrailScale));
	}

	UE_LOG(LogTemp, Log, TEXT("[GC_WeaponTrail] 拖尾已挂载 (父组件: %s)，等待 RemoveGameplayCue 停止发射。"), *GetNameSafe(AttachParent));
	return true;
}

bool UCGC_WeaponTrail::OnRemove_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	AActor* SearchOwner = ResolveWeaponActor(MyTarget);
	if (!SearchOwner)
	{
		SearchOwner = MyTarget;
	}
	if (!SearchOwner)
	{
		return false;
	}

	// 仅清理运行时动态生成的组件 (CreationMethod == Instance)，不影响武器自身的默认特效组件；
	// Deactivate 停止发射后由 bAutoDestroy 在粒子自然消亡后回收，避免拖尾瞬间消失的突兀感。
	TInlineComponentArray<UNiagaraComponent*> NiagaraComponents;
	SearchOwner->GetComponents<UNiagaraComponent>(NiagaraComponents);

	for (UNiagaraComponent* Component : NiagaraComponents)
	{
		if (Component && Component->CreationMethod == EComponentCreationMethod::Instance)
		{
			Component->Deactivate();
		}
	}

	return true;
}
