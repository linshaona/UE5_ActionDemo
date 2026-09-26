// make by linshao

#include "AbilitySystem/GameplayCue/CGC_HitReact.h"

#include "AbilitySystemGlobals.h"
#include "AbilitySystemComponent.h"
#include "Character/CBaseCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "TimerManager.h"
#include "GameplayTags/Tags.h"
#include "Utils/CGameFunctionLibrary.h"

namespace
{
	// 受击蒙太奇只做 4 个方向 Section (F_0/F_L_90/F_R_90/B_180), 斜 45° 就近折算: 前侧斜向归侧向, 后侧斜向归背面
	FName GetHitSectionName(const ECustomDirection HitDirection)
	{
		switch (HitDirection)
		{
			case ECustomDirection::F_L_45:
			case ECustomDirection::F_L_90: return FName(TEXT("F_L_90"));
			case ECustomDirection::F_R_45:
			case ECustomDirection::F_R_90: return FName(TEXT("F_R_90"));
			case ECustomDirection::B_L_45:
			case ECustomDirection::B_R_45:
			case ECustomDirection::B_180:  return FName(TEXT("B_180"));
			case ECustomDirection::F_0:
			default:                       return FName(TEXT("F_0"));
		}
	}
}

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

	// 2. 计算受击方向 (地面蒙太奇 Section 跳转与空中受击序列选择共用)
	ECustomDirection HitDirection = ECustomDirection::F_0;
	if (InstigatorActor)
	{
		const FVector AvatarForward = TargetCharacter->GetActorForwardVector();
		const FVector AvatarLocation = TargetCharacter->GetActorLocation();
		const FVector InstigatorLocation = InstigatorActor->GetActorLocation();
		const FVector ToInstigator = (InstigatorLocation - AvatarLocation).GetSafeNormal2D();

		HitDirection = UCGameFunctionLibrary::GetHitDirection(AvatarForward, ToInstigator);
	}

	// 3. 解析受击表现:
	//    - 击飞类等级 (KnockUp/BlowAway, 含伤害库把滞空目标的 Heavy 受击升级为 KnockUp 的情况)
	//      表现由 UCGC_Knockup 全权接管: 按等级确定性跳过受击动画, 不依赖 IsBeingLaunched 的复制时序;
	//    - 击飞浮空中的目标同样跳过受击动画 (会顶掉击飞位移的动画表现), 但顿帧反馈保留, 维持打击感
	//    - 滞空目标 (跳跃/下落) 播空中受击蒙太奇: 按受击方向跳 Section (与地面蒙太奇同约定)
	//    - 其余情况播地面受击蒙太奇
	const ACBaseCharacter* BaseTarget = Cast<ACBaseCharacter>(TargetCharacter);
	const bool bKnockupLevel = ReactionLevel == EHitReactionLevel::KnockUp || ReactionLevel == EHitReactionLevel::BlowAway;
	const bool bSkipHitMontage = bKnockupLevel || (BaseTarget && BaseTarget->IsBeingLaunched());
	const bool bTargetAirborne = !bSkipHitMontage && BaseTarget
		&& BaseTarget->GetCharacterMovement()
		&& BaseTarget->GetCharacterMovement()->IsFalling();

	bool bPlayedAirHit = false;
	if (bTargetAirborne)
	{
		bPlayedAirHit = PlayAirHitReact(TargetCharacter, HitDirection);
	}

	UAnimMontage* MontageToPlay = (bSkipHitMontage || bPlayedAirHit) ? nullptr : GetHitMontage(TargetCharacter, ReactionLevel);
	if (MontageToPlay)
	{
		// 4. 在各端本地按受击方向 Section 播放地面受击蒙太奇 (全端同步触发)
		FName DirectionSectionName = NAME_None;
		if (InstigatorActor)
		{
			DirectionSectionName = GetHitSectionName(HitDirection);
		}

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

bool UCGC_HitReact::PlayAirHitReact(ACharacter* TargetCharacter, const ECustomDirection HitDirection) const
{
	if (!AirHitMontage)
	{
		return false;
	}

	// 与地面受击同约定: 按受击方向跳 Section (F_0/F_L_90/F_R_90/B_180, 斜 45° 就近折算)
	TargetCharacter->PlayAnimMontage(AirHitMontage, 1.0f, GetHitSectionName(HitDirection));
	return true;
}
