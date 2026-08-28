// make by linshao

#include "AbilitySystem/GameplayCue/CPerfectDodge.h"

#include "GameFramework/Character.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "GameplayTags/Tags.h"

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

	// 5. 慢动作处理 (Time Dilation)
	// RawMagnitude 传递慢动作倍率 (例如 0.2f), NormalizedMagnitude 传递持续真实时间 (例如 0.25f)
	const float TimeDilation = Parameters.RawMagnitude > 0.0f ? Parameters.RawMagnitude : 0.2f;
	const float Duration = Parameters.NormalizedMagnitude > 0.0f ? Parameters.NormalizedMagnitude : 0.25f;

	// 联机门控：全局时停只属于单机——联网后一人慢动作会冻结全场（监听服务器上更会拖慢整局权威模拟）。
	// 网络对局中仅在「闪避者本机」做本地时停：服务端模拟与他人视角不受影响，只有闪避者自己看到世界变慢
	if (UWorld* World = TargetCharacter->GetWorld())
	{
		const ENetMode NetMode = World->GetNetMode();
		const bool bApplyTimeDilation = (NetMode == NM_Standalone)
			|| (NetMode == NM_Client && TargetCharacter->IsLocallyControlled());

		if (bApplyTimeDilation)
		{
			UGameplayStatics::SetGlobalTimeDilation(World, TimeDilation);

			FTimerHandle DilationTimerHandle;
			World->GetTimerManager().SetTimer(
				DilationTimerHandle,
				FTimerDelegate::CreateWeakLambda(TargetCharacter, [World]()
				{
					if (IsValid(World))
					{
						UGameplayStatics::SetGlobalTimeDilation(World, 1.0f);
					}
				}),
				Duration,
				false
			);
		}
	}

	return true;
}
