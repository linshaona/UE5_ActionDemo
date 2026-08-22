// make by linshao


#include "Utils/CGameFunctionLibrary.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/GameplayEffect/CSetAttackMode.h"
#include "AudioMixerBlueprintLibrary.h"
#include "KismetAnimationLibrary.h"
#include "Chaos/Convex.h"
#include "Character/CPlayerCharacter.h"
#include "Components/CLockedTargetComponent.h"
#include "MotionWarpingComponent.h"
#include "DSP/LoudnessAnalyzer.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PawnMovementComponent.h"
#include "Kismet/KismetMathLibrary.h"
#include "Utils/UCustomDefinition.h"

FVector UCGameFunctionLibrary::GetActorCenterPoint(AActor* Actor)
{
	if (!Actor) return FVector::ZeroVector;

	FVector Origin;
	FVector BoxExtent;

	Actor->GetActorBounds(
		true,
		Origin,
		BoxExtent
	);
	return Origin;

}

TArray<FTargetCandidate> UCGameFunctionLibrary::GetValidTargetCandidates(AActor* OwningPlayer, float SearchRadius)
{
	if (!OwningPlayer) return TArray<FTargetCandidate>();
	TArray<FTargetCandidate> Candidates;

	APlayerController* PC = ResolveOwningPlayerController(OwningPlayer);
	if (PC == nullptr) return TArray<FTargetCandidate>();

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(OwningPlayer);

	//进行overlap检测
	FCollisionShape Sphere = FCollisionShape::MakeSphere(SearchRadius);
	OwningPlayer->GetWorld()->OverlapMultiByChannel(
		Overlaps,
		OwningPlayer->GetActorLocation(),
		FQuat::Identity,
		ECC_Enemy,
		Sphere,
		QueryParams
	);

	int32 ViewportWidth, ViewportHeight;
	PC->GetViewportSize(ViewportWidth, ViewportHeight);//将屏幕转换为二维坐标

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Actor = Overlap.GetActor();
		if (!Actor || !Actor->ActorHasTag(EnemyTag))continue;

		FVector2D ScreenPos;
		FVector ActorPos = UCGameFunctionLibrary::GetActorCenterPoint(Actor);
		if (PC->ProjectWorldLocationToScreen(ActorPos, ScreenPos))
		{
			if (ScreenPos.X >= 0 && ScreenPos.Y >= 0 && ScreenPos.X < ViewportWidth && ScreenPos.Y < ViewportHeight)
			{
				//获取相机，进行射线检测，判断是否有阻挡
				FHitResult Hit;
				FVector CameraLoc;
				FRotator CameraRot;
				PC->GetPlayerViewPoint(CameraLoc, CameraRot);

				FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(TargetingTrace), true, OwningPlayer) ;

				//在visiblity上进行line射线检测,前者返回bool类型，检测到的对象存放在Hit中
				if (!OwningPlayer->GetWorld()->LineTraceSingleByChannel(Hit,CameraLoc,ActorPos,ECC_Visibility,TraceParams)
					|| Hit.GetActor()== Actor)
				{
					Candidates.Add(FTargetCandidate(Actor, 0.0f, ScreenPos));
				}
			}
		}
	}

	return Candidates;
}

ECustomDirection UCGameFunctionLibrary::GetDirection(const float& AngleDeg)
{
	if (AngleDeg >= -22.5f && AngleDeg <= 22.5f)
	{
		return ECustomDirection::F_0;
	}
	if (AngleDeg > 22.5f && AngleDeg <= 67.5f)
	{
		return ECustomDirection::F_R_45;
	}
	if (AngleDeg > 67.5f && AngleDeg <= 112.5f)
	{
		return ECustomDirection::F_R_90;
	}
	if (AngleDeg > 112.5f && AngleDeg <= 157.5f)
	{
		return ECustomDirection::B_R_45;
	}
	if (AngleDeg > 157.5f || AngleDeg < -157.5f)
	{
		return ECustomDirection::B_180;
	}
	if (AngleDeg >= -157.5f && AngleDeg < -112.5f)
	{
		return ECustomDirection::B_L_45;
	}
	if (AngleDeg >= -112.5f && AngleDeg < -67.5f)
	{
		return ECustomDirection::F_L_90;
	}
	if (AngleDeg >= -67.5f && AngleDeg < -22.5f)
	{
		return ECustomDirection::F_L_45;
	}

	return ECustomDirection::B_180;
}

ECustomDirection UCGameFunctionLibrary::GetHitDirection(const FVector& TargetForward, const FVector& ToInstigator)
{
		
	//向量点乘 a·b=|a||b|cos<a,b> 其中若a,b为单位向量，则有a·b=cos<a,b>,可以计算相对方向
	const float Dot = FVector::DotProduct(TargetForward,ToInstigator);
	if (Dot < -0.5f)
	{
		return ECustomDirection::B_180;
	}
	
	if (Dot < 0.5f)
	{
		//叉乘 axb=|a||b|sin<a,b>
		const FVector Cross = FVector::CrossProduct(TargetForward,ToInstigator);
		if (Cross.Z < 0.0f)
		{
			return ECustomDirection::F_L_90;
		}
		
		return ECustomDirection::F_R_90;
	}
	
	return ECustomDirection::F_0;
}

ECustomDirection UCGameFunctionLibrary::GetDirectionFromInput2D(const FVector2D& MoveInput)
{
 
	if (MoveInput.IsNearlyZero())
	{
		return ECustomDirection::B_180;
	}
	return ECustomDirection::B_180;
	// MoveInput.X 为左右(右+1/左-1), MoveInput.Y 为前后(前+1/后-1)
	// 在 UE 坐标系中 X 为前(+X), Y 为右(+Y)
	// 因此以正前方 FVector::ForwardVector (1,0,0) 为基准前向，输入向量转换为 FVector(MoveInput.Y, MoveInput.X, 0.0f)
	//return GetDirection(FVector::ForwardVector, FVector(MoveInput.Y, MoveInput.X, 0.0f));
}

FName UCGameFunctionLibrary::GetDirectionName(const ECustomDirection& HitDirection)
{
	switch (HitDirection)
	{
		case ECustomDirection::F_0:    return FName(TEXT("F_0"));
		case ECustomDirection::F_L_45: return FName(TEXT("F_L_45"));
		case ECustomDirection::F_R_45: return FName(TEXT("F_R_45"));
		case ECustomDirection::F_L_90: return FName(TEXT("F_L_90"));
		case ECustomDirection::F_R_90: return FName(TEXT("F_R_90"));
		case ECustomDirection::B_L_45: return FName(TEXT("B_L_45"));
		case ECustomDirection::B_R_45: return FName(TEXT("B_R_45"));
		case ECustomDirection::B_180:  return FName(TEXT("B_180"));
		default:                 return FName(TEXT("None"));
	}
}

float UCGameFunctionLibrary::GetForwardDirection(const ACharacter* Character)
{
	if (!Character)
		return 181.0f;
	
	if (!Character->GetCharacterMovement())
		return 181.0f;

	const FVector CurGroundAcceleration =FVector(1.0f,1.0f,0.0f) * Character->GetCharacterMovement()->GetCurrentAcceleration();
	const FRotator Rotation = Character->GetCharacterMovement()->GetLastUpdateRotation();
	
	if (CurGroundAcceleration.IsNearlyZero())
		return 181.0f;
	return UKismetAnimationLibrary::CalculateDirection(CurGroundAcceleration, Rotation);
}

FVector UCGameFunctionLibrary::GetForwardDirectionVector(const ACharacter* Character)
{
	if (!Character)
	{
		return FVector::ZeroVector;
	}

	// 1. 优先从 PlayerCharacter 获取输入的 2D 向量与摄像机视角，精确还原玩家推摇杆的世界方向
	if (const ACPlayerCharacter* PC = Cast<ACPlayerCharacter>(Character))
	{
		if (PC->GetHasMoveInput() && !PC->MovementVector.IsNearlyZero())
		{
			if (AController* Controller = PC->GetController())
			{
				const FRotator ControlRot = Controller->GetControlRotation();
				const FRotator YawRot(0.0f, ControlRot.Yaw, 0.0f);
				const FVector Forward = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
				const FVector Right = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);

				const FVector WorldInputDir = (Forward * PC->MovementVector.Y + Right * PC->MovementVector.X).GetSafeNormal2D();
				if (!WorldInputDir.IsNearlyZero())
				{
					return WorldInputDir;
				}
			}
		}
	}

	if (!Character->GetCharacterMovement())
	{
		return Character->GetActorForwardVector().GetSafeNormal2D();
	}

	// 2. 检查当前移动加速度或上一帧输入向量
	const FVector CurrentAccel2D = Character->GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D();
	if (!CurrentAccel2D.IsNearlyZero())
	{
		return CurrentAccel2D;
	}

	const FVector LastInput2D = Character->GetCharacterMovement()->GetLastInputVector().GetSafeNormal2D();
	if (!LastInput2D.IsNearlyZero())
	{
		return LastInput2D;
	}

	return Character->GetActorForwardVector().GetSafeNormal2D();
}

void UCGameFunctionLibrary::SetAttackMode(UAbilitySystemComponent* ASC,int32 NewMode)
{
	if (!ASC || !ASC->IsOwnerActorAuthoritative())
	{
		return;
	}

	static const FGameplayTag ModeTags[] =
	{
		CTags::Abilities::Player::NormalAttack::Mode::A,
		CTags::Abilities::Player::NormalAttack::Mode::B,
		CTags::Abilities::Player::NormalAttack::Mode::C,
		CTags::Abilities::Player::NormalAttack::Mode::D
	};

	if (NewMode < 0 || NewMode >= 4 || !ModeTags[NewMode].IsValid())
	{
		return;
	}

	// 1. 移除已有的模式 GE
	FGameplayTagContainer AllModeTags;
	for (int32 i = 0; i < 4; ++i)
	{
		if (ModeTags[i].IsValid())
		{
			AllModeTags.AddTag(ModeTags[i]);
		}
	}
	ASC->RemoveActiveEffectsWithGrantedTags(AllModeTags);

	// 2. 使用 UCSetAttackMode 动态注入目标模式的 Tag 并应用
	FGameplayEffectContextHandle ContextHandle = ASC->MakeEffectContext();
	FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(UCSetAttackMode::StaticClass(), 1.0f, ContextHandle);
	if (SpecHandle.IsValid())
	{
		SpecHandle.Data->DynamicGrantedTags.AddTag(ModeTags[NewMode]);
		ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
	}
}

FRotator UCGameFunctionLibrary::GetTargetRotate(AActor* Owner)
{
	ACPlayerCharacter* Character = Cast<ACPlayerCharacter>(Owner);

	if (!Character) return FRotator();

	FRotator CharacterRotation = Character->GetActorRotation();
	UCharacterMovementComponent* CMC =  Character->GetCharacterMovement();

	if (!CMC) return{0.0f,0.0f,0.0f};

	FVector LastInput = CMC->GetLastInputVector();


	if (LastInput.IsNearlyZero()) return CharacterRotation;

	const FRotator TargetRotator = UKismetMathLibrary::MakeRotFromX(LastInput);

	return TargetRotator;
}

void UCGameFunctionLibrary::UpdateCombatMotionWarpTarget(ACPlayerCharacter* Character, FName WarpTargetName, float MaxWarpDistance, float TargetOffsetDistance, const UAnimMontage* AttackMontage, bool bEnableTranslationWarp)
{
	if (!Character) return;

	UMotionWarpingComponent* MWComp = Character->FindComponentByClass<UMotionWarpingComponent>();
	if (!MWComp) return;

	const FVector CharLoc = Character->GetActorLocation();
	const FVector InputDir = GetForwardDirectionVector(Character);

	// 1. 优先检测：是否存在锁定的敌方目标
	if (UCLockedTargetComponent* LockComp = Character->FindComponentByClass<UCLockedTargetComponent>())
	{
		if (LockComp->GetLocked() && LockComp->GetCurLockedTarget())
		{
			AActor* LockedActor = LockComp->GetCurLockedTarget();
			const FVector EnemyLoc = LockedActor->GetActorLocation();
			const float Dist2D = FVector::Dist2D(CharLoc, EnemyLoc);

			if (Dist2D <= MaxWarpDistance)
			{
				const FRotator TargetRotation = (EnemyLoc - CharLoc).GetSafeNormal2D().Rotation();

				// 如果允许位移吸附 (例如第一招配置了 bEnableTranslationWarp = true)
				if (bEnableTranslationWarp)
				{
					FVector TargetLocation;
					if (Dist2D <= TargetOffsetDistance)
					{
						TargetLocation = CharLoc;
					}
					else
					{
						const FVector DirToChar = (CharLoc - EnemyLoc).GetSafeNormal2D();
						TargetLocation = EnemyLoc + DirToChar * TargetOffsetDistance;
					}
					TargetLocation.Z = CharLoc.Z;

					MWComp->AddOrUpdateWarpTargetFromLocationAndRotation(WarpTargetName, TargetLocation, TargetRotation);
				}
				else
				{
					// 未开启位移吸附：仅对齐朝向转向，目标位置保持角色自身位置，不产生强制突进
					MWComp->AddOrUpdateWarpTargetFromLocationAndRotation(WarpTargetName, CharLoc, TargetRotation);
				}
				return;
			}
		}
	}

	// 2. 无锁定目标（自由推摇杆攻击 / 自由出招）：
	// 仅根据输入方向（或当前朝向）更新旋转目标，目标点保持在原地，不产生额外向前强制位移
	const FVector FinalDir = !InputDir.IsNearlyZero() ? InputDir : Character->GetActorForwardVector().GetSafeNormal2D();
	const FRotator TargetRotation = FinalDir.Rotation();

	MWComp->AddOrUpdateWarpTargetFromLocationAndRotation(WarpTargetName, CharLoc, TargetRotation);
}
