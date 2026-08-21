// make by linshao


#include "Utils/CGameFunctionLibrary.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/GameplayEffect/CSetAttackMode.h"
#include "AudioMixerBlueprintLibrary.h"
#include "KismetAnimationLibrary.h"
#include "KismetAnimationLibrary.h"
#include "Chaos/Convex.h"
#include "Character/CPlayerCharacter.h"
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
	// 忽略Z轴高度差，投影到水平面并归一化
	const FVector Forward2D = TargetForward.GetSafeNormal2D();
	const FVector ToInstigator2D = ToInstigator.GetSafeNormal2D();

	if (Forward2D.IsNearlyZero() || ToInstigator2D.IsNearlyZero())
	{
		return ECustomDirection::F_0;
	}

	// 点乘与叉乘Z轴分量
	const float Dot = FVector::DotProduct(Forward2D, ToInstigator2D);
	const float CrossZ = FVector::CrossProduct(Forward2D, ToInstigator2D).Z;

	// 通过Atan2直接求得带符号的水平夹角 [-180, 180] 度 (UE左手坐标系: 右侧为正，左侧为负)
	const float AngleDeg = FMath::RadiansToDegrees(FMath::Atan2(CrossZ, Dot));

	// 8方向判定，每个扇区占45度（中心点 ±22.5度）
	return GetDirection(AngleDeg);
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
	if (!Character || !Character->GetCharacterMovement())
	{
		return FVector::ZeroVector;
	}

	// 1. 获取当前水平移动加速度
	const FVector CurrentAccel2D = Character->GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D();

	// 2. 如果有加速度/移动输入，直接返回该加速度的世界单位方向
	if (!CurrentAccel2D.IsNearlyZero())
	{
		return CurrentAccel2D;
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
