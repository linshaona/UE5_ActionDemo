// Fill out your copyright notice in the Description page of Project Settings.


#include "Components/CLockedTargetComponent.h"


#include "Character/CPlayerCharacter.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/KismetMathLibrary.h"
#include "Net/UnrealNetwork.h"
#include "Utils/CGameFunctionLibrary.h"


UCLockedTargetComponent::UCLockedTargetComponent()
{
	
	PrimaryComponentTick.bCanEverTick = true;

	SetIsReplicatedByDefault(true);
	
	//PlayerController = Cast<APlayerController>(OwnerCharacter->GetController());
	
	
}



void UCLockedTargetComponent::BeginPlay()
{
	Super::BeginPlay();

	OwnerCharacter = Cast<ACharacter>(GetOwner());
	
}

void UCLockedTargetComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	
	DOREPLIFETIME(UCLockedTargetComponent, bIsLocked);
	DOREPLIFETIME(UCLockedTargetComponent, CurLockedTarget);
}


void UCLockedTargetComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                            FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (bIsLocked && bEnableCameraTracking)
	{
		LookAtLockedTarget(DeltaTime);
	}
}



AActor* UCLockedTargetComponent::FindBestScreenTarget(AActor* OwningPlayer, float SearchRadius, float ScreenCenterWeight )
{
	if (!OwningPlayer) return nullptr;
	
	// OwningPlayer might be the Pawn/Character (GetOwner()), not the PlayerController.
	// Try to get the PlayerController from OwningPlayer whether it's already a controller or a pawn.
	APlayerController* PC = nullptr;
	if (APlayerController* AsPC = Cast<APlayerController>(OwningPlayer))
	{
		PC = AsPC;
	}
	else if (APawn* Pawn = Cast<APawn>(OwningPlayer))
	{
		PC = Cast<APlayerController>(Pawn->GetController());
	}
	if (PC == nullptr) return nullptr;
	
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
	
	TArray<FTargetCandidate> Candidates;
	int32 ViewportWidth, ViewportHeight;
	PC->GetViewportSize(ViewportWidth, ViewportHeight);//将屏幕转换为二维坐标
	FVector2D ScreenCenter(ViewportWidth / 2.0f, ViewportHeight / 2.0f);
	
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
					float DistFromCenter = FVector2D::Distance(ScreenPos,ScreenCenter)/(ViewportWidth*0.5f);//计算离屏幕中心的距离并做归一化
					float DistFromPlayer = FVector::Distance(OwningPlayer->GetActorLocation(),ActorPos)/SearchRadius;//计算离玩家的距离并做归一化
					float FinalScore = (DistFromCenter * ScreenCenterWeight) + (DistFromPlayer * (1.0f - ScreenCenterWeight));
					Candidates.Add(FTargetCandidate(Actor, FinalScore, ScreenPos));
				}
				
			}
		}
	}
	
	if (Candidates.Num() == 0)
	{
		return nullptr;
	}
	
	Candidates.Sort();
	return Candidates[0].Actor;
}

void UCLockedTargetComponent::HandleLocked(const bool Value)
{
	if (OwnerCharacter == nullptr) return;
	
	
	SetLockOn(Value);
	SetEnableCameraTracking(Value);
	//LookAtLockedTarget(GetWorld()->GetDeltaSeconds());
	
}



void UCLockedTargetComponent::SetLockOn(const bool Value)
{
	AActor* NewTarget = nullptr;

	if (Value)
	{
		NewTarget = FindBestScreenTarget(
			GetOwner(),
			LockedSearchRadius,
			0.6f
		);

		// 如果没有找到目标，直接返回，不进入锁定状态
		if (!NewTarget)
		{
			UE_LOG(LogTemp, Display, TEXT("SetLockOn: No target found within radius %f"), LockedSearchRadius);
			bIsLocked = false;
			CurLockedTarget = nullptr;
			bEnableCameraTracking = false;
			return;
		}

		UE_LOG(LogTemp, Display, TEXT("Found best target: %s"), *NewTarget->GetName());
	}

	// 客户端与服务端均立即更新本地状态（客户端预测/本地即时生效）
	bIsLocked = Value;
	CurLockedTarget = NewTarget;
	bEnableCameraTracking = Value;
	OnLockStateChanged.Broadcast(bIsLocked);

	// 客户端发送RPC同步给服务端
	if (!GetOwner()->HasAuthority())
	{
		ServerSetLockOn(Value, NewTarget);
	}
}

void UCLockedTargetComponent::ServerSetLockOn_Implementation(bool bNewLocked, AActor* NewTarget)
{
	bIsLocked = bNewLocked;
	CurLockedTarget = bNewLocked ? NewTarget : nullptr;
	bEnableCameraTracking = bNewLocked;
	OnLockStateChanged.Broadcast(bIsLocked);
}

void UCLockedTargetComponent::LookAtLockedTarget(float DeltaTime)
{
	if (!bEnableCameraTracking)  // 添加这一行
		return;
	
	//UE_LOG(LogTemp,Display,TEXT("LookAtLockedTarget: bIsLocked=%d, CurLockedTarget=%s"), bIsLocked, CurLockedTarget ? *CurLockedTarget->GetName() : TEXT("None"));
	
	if (!bIsLocked || !CurLockedTarget || !OwnerCharacter)
		return;
	
	//只在本地控制端执行
	if (!OwnerCharacter->IsLocallyControlled()) return;
	
	if (!OwnerCharacter->GetController())
		return;
	
	FVector TargetLocation = UCGameFunctionLibrary::GetActorCenterPoint(CurLockedTarget);
	
	//TargetLocation += LockedTargetOffset;

	
	//锁定胸部骨骼的位置 后续再完善
	//if (USkeletalMeshComponent* Mesh = CurLockedTarget->FindComponentByClass<USkeletalMeshComponent>())
	//{
	//	TargetLocation = Mesh->GetSocketLocation(FName("Spine_03")); // 假设胸部骨骼名
	//}

	const FRotator LookAtRot = UKismetMathLibrary::FindLookAtRotation(OwnerCharacter->GetActorLocation(), TargetLocation);

	//const FRotator CurrentRot = OwnerCharacter->GetActorRotation();
	const FRotator CurrentRot = OwnerCharacter->GetController()->GetControlRotation();
	
	const FRotator TargetRot = FRotator(LookAtRot.Pitch+LockedPitchOffset,LookAtRot.Yaw,0.0f);

	const FRotator NewRot = FMath::RInterpTo(CurrentRot,TargetRot,DeltaTime,TurnInterpSpeed);

	OwnerCharacter->GetController()->SetControlRotation(NewRot);

}

void UCLockedTargetComponent::SetEnableCameraTracking(bool bEnable)
{
	bEnableCameraTracking = bEnable;
}

void UCLockedTargetComponent::OnRep_IsLocked()
{
	bEnableCameraTracking = bIsLocked;
	OnLockStateChanged.Broadcast(bIsLocked);
}

