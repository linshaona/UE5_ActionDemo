// make by linshao


#include "AbilitySystem/GameplayCue/CGC_BaseHitReact.h"

#include "AbilitySystemGlobals.h"
#include "AbilitySystemComponent.h"
#include "Character/CBaseCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraShakeBase.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "TimerManager.h"
#include "GameplayTags/Tags.h"
#include "Notify/CHitReactWindow.h"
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

bool UCGC_BaseHitReact::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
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
	const bool bHeavyImpact = ReactionLevel == EHitReactionLevel::Heavy
		|| ReactionLevel == EHitReactionLevel::KnockDown
		|| ReactionLevel == EHitReactionLevel::KnockUp
		|| ReactionLevel == EHitReactionLevel::BlowAway;

	// 1.5 命中点粒子/音效/本机震屏（独立于受击蒙太奇跳过逻辑：霸体/浮空/倒地追击同样有真实打击火花）
	{
		const FVector ImpactLoc = Parameters.Location.IsZero() ? TargetCharacter->GetActorLocation() : FVector(Parameters.Location);
		const FRotator ImpactRot = Parameters.Normal.IsNearlyZero()
			? TargetCharacter->GetActorRotation()
			: FVector(Parameters.Normal).Rotation();

		UNiagaraSystem* ChosenVFX = (bHeavyImpact && HeavyHitVFX) ? HeavyHitVFX.Get() : LightHitVFX.Get();
		if (ChosenVFX)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				TargetCharacter->GetWorld(), ChosenVFX, ImpactLoc, ImpactRot, HitVFXScale, true, true);
		}

		if (HitSound)
		{
			UGameplayStatics::PlaySoundAtLocation(TargetCharacter, HitSound, ImpactLoc);
		}

		TSubclassOf<UCameraShakeBase> ChosenShake = (bHeavyImpact && HeavyHitCameraShake)
			? HeavyHitCameraShake
			: LightHitCameraShake;
		if (ChosenShake && HitCameraShakeScale > 0.0f)
		{
			auto TryPlayLocalShake = [&](const AActor* CandidateActor)
			{
				const APawn* CandidatePawn = Cast<APawn>(CandidateActor);
				if (CandidatePawn && CandidatePawn->IsLocallyControlled())
				{
					if (APlayerController* PC = Cast<APlayerController>(CandidatePawn->GetController()))
					{
						PC->ClientStartCameraShake(ChosenShake, HitCameraShakeScale);
					}
				}
			};
			TryPlayLocalShake(TargetCharacter);
			if (InstigatorActor != TargetCharacter)
			{
				TryPlayLocalShake(InstigatorActor);
			}
		}
	}

	// 2. 计算受击方向 (地面蒙太奇 Section 跳转与空中受击共用)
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
	//    - 破韧倒地/击飞锁内 (Abilities.State.Knockdown) 的目标跳过受击动画:
	//      倒地/起身蒙太奇由 UCGC_Knockdown 接管, 普通受击蒙太奇会把它们顶出蒙太奇槽位
	//    - 滞空目标 (跳跃/下落) 走空中受击钩子: 基类不处理 (回退地面受击蒙太奇), 玩家子类按方向 Section 播空中蒙太奇
	//    - 其余情况播地面受击蒙太奇
	const ACBaseCharacter* BaseTarget = Cast<ACBaseCharacter>(TargetCharacter);
	const bool bKnockupLevel = ReactionLevel == EHitReactionLevel::KnockUp || ReactionLevel == EHitReactionLevel::BlowAway;
	const UAbilitySystemComponent* TargetASC = BaseTarget ? BaseTarget->GetAbilitySystemComponent() : nullptr;
	const bool bSkipHitMontage = bKnockupLevel || (BaseTarget && BaseTarget->IsBeingLaunched())
		|| (TargetASC && TargetASC->HasMatchingGameplayTag(CTags::Abilities::State::Knockdown));
	const bool bTargetAirborne = !bSkipHitMontage && BaseTarget
		&& BaseTarget->GetCharacterMovement()
		&& BaseTarget->GetCharacterMovement()->IsFalling();

	FName DirectionSectionName = NAME_None;
	if (InstigatorActor)
	{
		DirectionSectionName = GetHitSectionName(HitDirection);
	}

	bool bPlayedAirHit = false;
	if (bTargetAirborne)
	{
		bPlayedAirHit = PlayAirHitReact(TargetCharacter, DirectionSectionName);
	}

	UAnimMontage* MontageToPlay = (bSkipHitMontage || bPlayedAirHit) ? nullptr : GetHitMontage(TargetCharacter, ReactionLevel);
	if (MontageToPlay)
	{
		// 4. 在各端本地按受击方向 Section 播放地面受击蒙太奇 (全端同步触发)。
		// ACharacter::PlayAnimMontage 内部 Montage_Play 默认 bStopAllMontages=true——播之前全停
		// 角色身上所有活动蒙太奇（与槽位无关）：正常受击（打断）正是靠这一下顶掉攻击蒙太奇、
		// 令攻击 GA 的 PlayMontageAndWait 收到 Interrupted 被动结束；硬直保护受击（伤害库判定
		// 目标出招保护中，随参数下发 HitReactOverlay 标记）必须绕开它——bStopAllMontages=false
		// 播放，受击蒙太奇（UpperBody 槽位）与攻击蒙太奇（DefaultSlot）并存叠加，攻击继续打完
		const bool bOverlayMode = Parameters.AggregatedTargetTags.HasTag(CTags::Status::HitReactOverlay);
		PlayHitMontageWithBridge(TargetCharacter, MontageToPlay, DirectionSectionName, bOverlayMode);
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

UAnimMontage* UCGC_BaseHitReact::GetHitMontage_Implementation(AActor* TargetActor, EHitReactionLevel ReactionLevel) const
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

bool UCGC_BaseHitReact::PlayAirHitReact(ACharacter* /*TargetCharacter*/, FName /*DirectionSectionName*/) const
{
	// 基类无空中受击表现: 滞空目标回退地面受击蒙太奇; 玩家子类 UCGC_PlayerHitReact 覆盖实现
	return false;
}

float UCGC_BaseHitReact::PlayHitMontageWithBridge(ACharacter* TargetCharacter, UAnimMontage* MontageToPlay,
                                                  const FName DirectionSectionName, const bool bOverlayMode) const
{
	if (!TargetCharacter || !MontageToPlay)
	{
		return 0.f;
	}

	if (bOverlayMode)
	{
		if (USkeletalMeshComponent* TargetMeshComp = TargetCharacter->GetMesh())
		{
			if (UAnimInstance* Anim = TargetMeshComp->GetAnimInstance())
			{
				const float PlayRet = Anim->Montage_Play(MontageToPlay, 1.0f, EMontagePlayReturnType::MontageLength, 0.f, /*bStopAllMontages=*/false);
				if (PlayRet > 0.f && DirectionSectionName != NAME_None)
				{
					Anim->Montage_JumpToSection(DirectionSectionName, MontageToPlay);
				}
				return PlayRet;
			}
		}
		return 0.f;
	}

	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(TargetCharacter);
	const bool bUseBridge = TargetASC && UCHitReactWindow::MontageHasHitReactWindow(MontageToPlay);
	const uint32 BridgeSerial = bUseBridge ? UCHitReactWindow::BeginPreTickBridge(TargetASC) : 0;

	const float PlayRet = TargetCharacter->PlayAnimMontage(MontageToPlay, 1.0f, DirectionSectionName);
	if (BridgeSerial != 0)
	{
		UAnimInstance* Anim = TargetCharacter->GetMesh() ? TargetCharacter->GetMesh()->GetAnimInstance() : nullptr;
		if (PlayRet > 0.f && Anim)
		{
			FOnMontageEnded EndDelegate;
			EndDelegate.BindWeakLambda(TargetASC, [WeakASC = TWeakObjectPtr<UAbilitySystemComponent>(TargetASC), BridgeSerial](UAnimMontage* /*Montage*/, bool /*bInterrupted*/)
			{
				UCHitReactWindow::ReleasePreTickBridgeIfMatches(WeakASC.Get(), BridgeSerial);
			});
			Anim->Montage_SetEndDelegate(EndDelegate, MontageToPlay);
		}
		else
		{
			UCHitReactWindow::ReleasePreTickBridgeIfMatches(TargetASC, BridgeSerial);
		}
	}

	return PlayRet;
}
