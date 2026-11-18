// make by linshao

#include "AbilitySystem/GameplayCue/CPerfectDodge.h"

#include "Character/CPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "GameplayTags/Tags.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"

UCPerfectDodge::UCPerfectDodge()
{
	// 绑定 GameplayCue 标签 (GameplayCue.Combat.PerfectDodge)
//	GameplayCueTag = CTags::GameplayCue::Combat::PerfectDodgeCue;
}

bool UCPerfectDodge::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	ACharacter* TargetCharacter = Cast<ACharacter>(MyTarget);
	if (!TargetCharacter)
	{
		TargetCharacter = Cast<ACharacter>(const_cast<AActor*>(Parameters.Instigator.Get()));
	}
	if (!TargetCharacter)
	{
		TargetCharacter = Cast<ACharacter>(const_cast<UObject*>(Parameters.SourceObject.Get()));
	}

	if (!TargetCharacter)
	{
		return false;
	}

	// 1. 获取当前角色 Mesh 的 AnimInstance
	if (USkeletalMeshComponent* Mesh = TargetCharacter->GetMesh())
	{
		if (UAnimInstance* AnimInstance = Mesh->GetAnimInstance())
		{
			// 2. 获取当前正在播放的蒙太奇
			UAnimMontage* CurrentMontage = AnimInstance->GetCurrentActiveMontage();
			if (CurrentMontage)
			{
				// 3. 获取当前 Section 名字
				const FName CurrentSectionName = AnimInstance->Montage_GetCurrentSection(CurrentMontage);
				if (CurrentSectionName != NAME_None)
				{
					const FString CurrentSectionStr = CurrentSectionName.ToString();

					// 避免已经是 P_ 开头的 Section 时重复拼接
					FName TargetSectionName = CurrentSectionName;
					if (!CurrentSectionStr.StartsWith(TEXT("P_")))
					{
						TargetSectionName = FName(*(TEXT("P_") + CurrentSectionStr));
					}

					// 4. 跳转至带 P_ 前缀的完美闪避 Section (例如 B_180 -> P_B_180)
					if (CurrentMontage->IsValidSectionName(TargetSectionName))
					{
						AnimInstance->Montage_JumpToSection(TargetSectionName, CurrentMontage);
						UE_LOG(LogTemp, Display, TEXT("[CPerfectDodge] Jumped Montage [%s] Section from [%s] to [%s] on Actor [%s]"),
							*GetNameSafe(CurrentMontage), *CurrentSectionStr, *TargetSectionName.ToString(), *GetNameSafe(TargetCharacter));
					}
				}
			}
		}
	}

	// 5. 完美闪避闪光/残影粒子与音效（全端可见）
	{
		USkeletalMeshComponent* MeshComp = TargetCharacter->GetMesh();
		FVector SpawnLoc = TargetCharacter->GetActorLocation();
		if (VFXSocketName != NAME_None && MeshComp && MeshComp->DoesSocketExist(VFXSocketName))
		{
			SpawnLoc = MeshComp->GetSocketLocation(VFXSocketName);
		}
		SpawnLoc += VFXOffset;

		if (PerfectDodgeVFX)
		{
			if (bAttachVFXToCharacter && MeshComp)
			{
				UNiagaraFunctionLibrary::SpawnSystemAttached(
					PerfectDodgeVFX, MeshComp, VFXSocketName, VFXOffset, FRotator::ZeroRotator,
					EAttachLocation::KeepRelativeOffset, true);
			}
			else
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(
					TargetCharacter->GetWorld(), PerfectDodgeVFX, SpawnLoc, TargetCharacter->GetActorRotation());
			}
		}

		if (PerfectDodgeSound)
		{
			UGameplayStatics::PlaySoundAtLocation(TargetCharacter, PerfectDodgeSound, SpawnLoc);
		}
	}

	// 6. 镜头拉近表现：函数内部自带本地控制端门控，联机时只有闪避者自己推镜
	if (ACPlayerCharacter* PlayerCharacter = Cast<ACPlayerCharacter>(TargetCharacter))
	{
		PlayerCharacter->PlayPerfectDodgeCameraZoom();
	}

	return true;
}
