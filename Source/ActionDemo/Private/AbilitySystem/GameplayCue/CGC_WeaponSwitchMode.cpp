// make by linshao

#include "AbilitySystem/GameplayCue/CGC_WeaponSwitchMode.h"
#include "Gameobjects/CWeapon.h"
#include "GameplayTags/Tags.h"
#include "Components/ChildActorComponent.h"

//死亡要禁止
UCGC_WeaponSwitchMode::UCGC_WeaponSwitchMode()
{
	//GameplayCueTag = CTags::GameplayCue::Combat::SwitchMode;
}

bool UCGC_WeaponSwitchMode::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	if (!MyTarget)
	{
		return false;
	}

	const int32 TargetMode = FMath::RoundToInt(Parameters.RawMagnitude);

	// 1. 优先通过 ChildActorComponent 寻找挂在角色身上的武器
	TArray<UChildActorComponent*> ChildComps;
	MyTarget->GetComponents<UChildActorComponent>(ChildComps);
	for (UChildActorComponent* Comp : ChildComps)
	{
		if (ACWeapon* WeaponActor = Cast<ACWeapon>(Comp->GetChildActor()))
		{
			WeaponActor->SwitchModeColor(TargetMode);
			return true;
		}
	}

	// 2. 备用策略：在 AttachedActors 中寻找 ACWeapon
	TArray<AActor*> AttachedActors;
	MyTarget->GetAttachedActors(AttachedActors);
	for (AActor* Attached : AttachedActors)
	{
		if (ACWeapon* WeaponActor = Cast<ACWeapon>(Attached))
		{
			WeaponActor->SwitchModeColor(TargetMode);
			return true;
		}
	}

	return false;
}
