// make by linshao

#include "AbilitySystem/GameplayCue/CGC_WeaponSwitchMode.h"
#include "Gameobjects/CWeapon.h"
#include "GameplayTags/Tags.h"
#include "Components/ChildActorComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "TimerManager.h"

//死亡要禁止
UCGC_WeaponSwitchMode::UCGC_WeaponSwitchMode()
{
}

bool UCGC_WeaponSwitchMode::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	if (!MyTarget)
	{
		return false;
	}

	const int32 TargetMode = FMath::RoundToInt(Parameters.RawMagnitude);
	ACWeapon* FoundWeapon = nullptr;

	// 1. 优先通过 ChildActorComponent 寻找挂在角色身上的武器
	TArray<UChildActorComponent*> ChildComps;
	MyTarget->GetComponents<UChildActorComponent>(ChildComps);
	for (UChildActorComponent* Comp : ChildComps)
	{
		if (ACWeapon* WeaponActor = Cast<ACWeapon>(Comp->GetChildActor()))
		{
			FoundWeapon = WeaponActor;
			break;
		}
	}

	// 2. 备用策略：在 AttachedActors 中寻找 ACWeapon
	if (!FoundWeapon)
	{
		TArray<AActor*> AttachedActors;
		MyTarget->GetAttachedActors(AttachedActors);
		for (AActor* Attached : AttachedActors)
		{
			if (ACWeapon* WeaponActor = Cast<ACWeapon>(Attached))
			{
				FoundWeapon = WeaponActor;
				break;
			}
		}
	}

	if (!FoundWeapon)
	{
		return false;
	}

	FoundWeapon->SwitchModeColor(TargetMode);

	// 3. 切刀瞬间刀身粒子与音效反馈
	UNiagaraSystem* ChosenVFX = nullptr;
	if (ModeSwitchVFX.IsValidIndex(TargetMode) && ModeSwitchVFX[TargetMode])
	{
		ChosenVFX = ModeSwitchVFX[TargetMode].Get();
	}
	else if (ModeSwitchVFX.Num() > 0 && ModeSwitchVFX[0])
	{
		ChosenVFX = ModeSwitchVFX[0].Get();
	}

	USceneComponent* AttachComp = FoundWeapon->GetRootComponent();
	if (ChosenVFX && AttachComp)
	{
		static const FName SwitchFXTag(TEXT("WeaponSwitchFX"));

		// 清理上一次切刀尚未消散的同源特效，防止快速连切架势混色
		TArray<UNiagaraComponent*> ExistingFXComps;
		FoundWeapon->GetComponents<UNiagaraComponent>(ExistingFXComps);
		for (UNiagaraComponent* Comp : ExistingFXComps)
		{
			if (Comp && Comp->ComponentHasTag(SwitchFXTag))
			{
				Comp->DeactivateImmediate();
				Comp->DestroyComponent();
			}
		}

		UNiagaraComponent* SpawnedComp = UNiagaraFunctionLibrary::SpawnSystemAttached(
			ChosenVFX, AttachComp, WeaponVFXSocket, FVector::ZeroVector, FRotator::ZeroRotator,
			EAttachLocation::KeepRelativeOffset, true);
		if (SpawnedComp)
		{
			SpawnedComp->ComponentTags.AddUnique(SwitchFXTag);
			if (SwitchVFXDuration > 0.0f && FoundWeapon->GetWorld())
			{
				FTimerHandle StopTimerHandle;
				FoundWeapon->GetWorldTimerManager().SetTimer(
					StopTimerHandle,
					FTimerDelegate::CreateWeakLambda(SpawnedComp, [SpawnedComp]()
					{
						if (IsValid(SpawnedComp))
						{
							SpawnedComp->Deactivate();
						}
					}),
					SwitchVFXDuration,
					false
				);
			}
		}
	}
	if (SwitchSound)
	{
		UGameplayStatics::PlaySoundAtLocation(FoundWeapon, SwitchSound, FoundWeapon->GetActorLocation());
	}

	return true;
}
