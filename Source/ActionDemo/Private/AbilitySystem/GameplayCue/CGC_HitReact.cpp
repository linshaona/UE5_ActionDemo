// make by linshao

#include "AbilitySystem/GameplayCue/CGC_HitReact.h"

#include "AbilitySystemGlobals.h"
#include "AbilitySystemComponent.h"
#include "Character/CBaseCharacter.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "TimerManager.h"
#include "GameplayTags/Tags.h"
#include "Utils/CGameFunctionLibrary.h"

UCGC_HitReact::UCGC_HitReact()
{
	// 绑定 GameplayCue 标签 (以 GameplayCue. 开头)
	//GameplayCueTag = CTags::GameplayCue::Combat::HitReact;

	
}

bool UCGC_HitReact::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	//UE_LOG(LogTemp,Display,TEXT("Execute"));
	ACharacter* TargetCharacter = Cast<ACharacter>(MyTarget);
	if (!TargetCharacter)
	{
		return false;
	}

	// 已死亡的目标不再播受击表现（防止多段伤害/并发命中在死亡蒙太奇之后覆盖同一动画槽位）
	if (UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(TargetCharacter))
	{
		if (TargetASC->HasMatchingGameplayTag(CTags::Status::Dead))
		{
			return true;
		}
	}

	const AActor* InstigatorActor = Parameters.Instigator.Get();
	if (!InstigatorActor)
	{
		InstigatorActor = Parameters.EffectCauser.Get();
	}

	// 1. 获取受击等级 (通过 RawMagnitude 传递)
	const EHitReactionLevel ReactionLevel = static_cast<EHitReactionLevel>(FMath::RoundToInt(Parameters.RawMagnitude));

	// 2. 解析受击蒙太奇：击飞浮空中的目标跳过蒙太奇（会顶掉击飞位移的动画表现），
	//    但顿帧反馈保留，维持打击感
	const ACBaseCharacter* BaseTarget = Cast<ACBaseCharacter>(TargetCharacter);
	const bool bSkipHitMontage = BaseTarget && BaseTarget->IsBeingLaunched();

	UAnimMontage* MontageToPlay = bSkipHitMontage ? nullptr : GetHitMontage(TargetCharacter, ReactionLevel);
	if (MontageToPlay)
	{
		// 3. 计算受击方向 (根据受击者前向与受击者指向攻击者的向量计算 4 方向 Section: F_0, B_180, F_L_90, F_R_90)
		FName DirectionSectionName = NAME_None;
		if (InstigatorActor)
		{
			const FVector AvatarForward = TargetCharacter->GetActorForwardVector();
			const FVector AvatarLocation = TargetCharacter->GetActorLocation();
			const FVector InstigatorLocation = InstigatorActor->GetActorLocation();
			const FVector ToInstigator = (InstigatorLocation - AvatarLocation).GetSafeNormal2D();

			const ECustomDirection HitDirection = UCGameFunctionLibrary::GetHitDirection(AvatarForward, ToInstigator);
			DirectionSectionName = UCGameFunctionLibrary::GetDirectionName(HitDirection);
		}

		// 4. 在各端本地播放受击蒙太奇 (全端同步触发)
		TargetCharacter->PlayAnimMontage(MontageToPlay, 1.0f, DirectionSectionName);
	}

	// 5. 消费 NormalizedMagnitude 实现局部骨骼动画顿帧 (HitStop)，避免修改 Actor/World 的 CustomTimeDilation
	const float HitStopDuration = Parameters.NormalizedMagnitude;
	if (HitStopDuration > 0.0f)
	{
		// (1) 受击者 Mesh 局部暂停
		if (USkeletalMeshComponent* TargetMesh = TargetCharacter->GetMesh())
		{
			TargetMesh->GlobalAnimRateScale = 0.0f;

			FTimerHandle TargetTimerHandle;
			TargetCharacter->GetWorldTimerManager().SetTimer(
				TargetTimerHandle,
				FTimerDelegate::CreateWeakLambda(TargetMesh, [TargetMesh]()
				{
					if (IsValid(TargetMesh))
					{
						TargetMesh->GlobalAnimRateScale = 1.0f;
					}
				}),
				HitStopDuration,
				false
			);
		}

		// (2) 攻击者 Mesh 局部暂停（打击感双向反馈）
		if (const ACharacter* InstigatorChar = Cast<ACharacter>(InstigatorActor))
		{
			if (USkeletalMeshComponent* InstigatorMesh = InstigatorChar->GetMesh())
			{
				InstigatorMesh->GlobalAnimRateScale = 0.0f;

				FTimerHandle InstigatorTimerHandle;
				InstigatorChar->GetWorldTimerManager().SetTimer(
					InstigatorTimerHandle,
					FTimerDelegate::CreateWeakLambda(InstigatorMesh, [InstigatorMesh]()
					{
						if (IsValid(InstigatorMesh))
						{
							InstigatorMesh->GlobalAnimRateScale = 1.0f;
						}
					}),
					HitStopDuration,
					false
				);
			}
		}
	}

	return true;
}

UAnimMontage* UCGC_HitReact::GetHitMontage_Implementation(AActor* TargetActor, EHitReactionLevel ReactionLevel) const
{
	// 击飞类等级（KnockUp/BlowAway）的受击表现完全由 UCGC_Knockup 接管（位移 + 专属蒙太奇 +
	// 起身衔接），此处不播受击蒙太奇，避免与击飞蒙太奇在同帧互相顶掉
	if (ReactionLevel == EHitReactionLevel::KnockUp || ReactionLevel == EHitReactionLevel::BlowAway)
	{
		return nullptr;
	}

	if (ReactionLevel == EHitReactionLevel::Heavy && HeavyHitMontage)
	{
		return HeavyHitMontage;
	}

	return DefaultHitMontage;
}
