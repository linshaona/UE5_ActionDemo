// Fill out your copyright notice in the Description page of Project Settings.


#include "Components/CLockedTargetComponent.h"


#include "AbilitySystem/CBaseAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CBaseCharacter.h"
#include "GameFramework/Character.h"
#include "GameplayTags/Tags.h"
#include "Kismet/KismetMathLibrary.h"
#include "Net/UnrealNetwork.h"
#include "Settings/CGameUserSettings.h"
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

	// 锁定镜头参数以玩家本地设置为准（三个参数都只在本地控制端使用，不参与复制）；
	// 监听设置应用广播，保证对局中改设置点应用后立即生效
	SyncFromUserSettings();
	if (UCGameUserSettings* Settings = UCGameUserSettings::GetActionDemoSettings())
	{
		Settings->OnSettingsApplied.AddDynamic(this, &UCLockedTargetComponent::HandleSettingsApplied);
	}
}

void UCLockedTargetComponent::HandleSettingsApplied()
{
	SyncFromUserSettings();
}

void UCLockedTargetComponent::SyncFromUserSettings()
{
	if (const UCGameUserSettings* Settings = UCGameUserSettings::GetActionDemoSettings())
	{
		TurnInterpSpeed = FMath::Clamp(Settings->LockOnTurnInterpSpeed, 1.0f, 10.0f);
		LockedPitchOffset = Settings->LockedPitchOffset;
		bEnableOcclusionCheck = Settings->bEnableLockOnOcclusionCheck;
		// 切换灵敏度是倍率不是终值：设计师基准阈值在 BP 上（SwitchInputThreshold），玩家滑条缩放它
		SwitchSensitivityScale = FMath::Clamp(Settings->LockOnSwitchSensitivity, 0.1f, 3.0f);
	}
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

	// 校验与镜头追踪只在本地控制端执行（自动解锁经由 SetLockOn 内的 RPC 同步给服务端）
	if (!bIsLocked || !OwnerCharacter || !OwnerCharacter->IsLocallyControlled()) return;

	if (const ACBaseCharacter* Character = Cast<ACBaseCharacter>(OwnerCharacter); Character && !Character->GetAlive())
	{
		HandleLocked(false);
		return;
	}

	// 鼠标切换输入按帧指数衰减：离散的小抖动在累积到阈值前就被抹掉，
	// 只挂输入事件不挂 Tick 的话，鼠标停住的瞬间累积值会冻结、下次轻碰直接越过阈值
	PendingSwitchInput *= FMath::Exp(-SwitchInputDecayRate * DeltaTime);

	// 降低物理射线频率至约 15Hz，累积计时传入以保证 BreakLockDelay 宽限期统计精准
	TargetValidationTimer += DeltaTime;
	if (TargetValidationTimer >= TargetValidationInterval)
	{
		ValidateLockedTarget(TargetValidationTimer);
		TargetValidationTimer = 0.0f;
	}

	if (bIsLocked && bEnableCameraTracking)
	{
		LookAtLockedTarget(DeltaTime);
	}
}

void UCLockedTargetComponent::ValidateLockedTarget(float DeltaTime)
{
	AActor* Target = CurLockedTarget;
	bool bTargetLost = !IsValid(Target);
	const TCHAR* LostReason = TEXT("Invalid");

	if (!bTargetLost)
	{
		// 1. 死亡：Dead 标签或血量已归零
		bTargetLost = IsTargetDead(Target);
		if (bTargetLost) LostReason = TEXT("Dead");

		// 2. 超出锁定搜索半径
		if (!bTargetLost)
		{
			const float Dist = FVector::Dist(OwnerCharacter->GetActorLocation(), Target->GetActorLocation());
			bTargetLost = Dist > LockedSearchRadius;
			if (bTargetLost) LostReason = TEXT("OutOfRange");
		}

		// 3. 被遮挡：相机到目标中心的可见性射线，判定口径与 GetValidTargetCandidates 的选目标遮挡检测一致
		if (!bTargetLost && bEnableOcclusionCheck)
		{
			APlayerController* PC = ResolveOwningPlayerController(OwnerCharacter);
			if (PC)
			{
				FVector CameraLoc;
				FRotator CameraRot;
				PC->GetPlayerViewPoint(CameraLoc, CameraRot);
				const FVector TargetPoint = UCGameFunctionLibrary::GetActorCenterPoint(Target);

				FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(LockOnOcclusionTrace), true, OwnerCharacter);
				FHitResult Hit;
				if (GetWorld()->LineTraceSingleByChannel(Hit, CameraLoc, TargetPoint, ECC_Visibility, TraceParams))
				{
					// 打中目标本体或其附属物（武器等）仍算可见，打中其它物体才算被遮挡
					AActor* HitActor = Hit.GetActor();
					bTargetLost = HitActor && !HitActor->IsOwnedBy(Target);
					if (bTargetLost) LostReason = TEXT("Occluded");
				}
			}
		}
	}

	if (!bTargetLost)
	{
		LostTargetTime = 0.0f;
		return;
	}

	// 宽限期：目标只是短暂不可锁定（翻滚出界、转角遮挡一瞬间）不立即断锁，持续无效才取消锁定
	LostTargetTime += DeltaTime;
	if (LostTargetTime >= BreakLockDelay)
	{
		UE_LOG(LogTemp, Warning, TEXT("[LOCK-DBG] Auto unlock: target=%s reason=%s"),
			Target ? *Target->GetName() : TEXT("None"), LostReason);
		LostTargetTime = 0.0f;
		SetLockOn(false);
	}
}

bool UCLockedTargetComponent::IsTargetDead(const AActor* Target)
{
	const ACBaseCharacter* TargetChar = Cast<ACBaseCharacter>(Target);
	if (!TargetChar) return false;

	UAbilitySystemComponent* ASC = TargetChar->GetAbilitySystemComponent();
	if (!ASC) return false;

	// 服务端/宿主端直接读 Dead 标签；远端客户端拿不到该 loose tag，用复制过来的血量兜底
	if (ASC->HasMatchingGameplayTag(CTags::Status::Dead)) return true;

	const UCBaseAttributeSet* BaseSet = ASC->GetSet<UCBaseAttributeSet>();
	return BaseSet && BaseSet->GetHealth() <= 0.0f;
}



AActor* UCLockedTargetComponent::FindBestScreenTarget(AActor* OwningPlayer, float SearchRadius, float ScreenCenterWeight)
{
	if (!OwningPlayer) return nullptr;

	TArray<FTargetCandidate> Candidates = UCGameFunctionLibrary::GetValidTargetCandidates(OwningPlayer, SearchRadius);
	if (Candidates.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[LOCK-DBG] FindBestScreenTarget: 0 valid candidates (radius=%.0f)"), SearchRadius);
		return nullptr;
	}

	APlayerController* PC = ResolveOwningPlayerController(OwningPlayer);
	if (PC == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[LOCK-DBG] FindBestScreenTarget: PlayerController is NULL"));
		return nullptr;
	}

	int32 ViewportWidth, ViewportHeight;
	PC->GetViewportSize(ViewportWidth, ViewportHeight);
	FVector2D ScreenCenter(ViewportWidth / 2.0f, ViewportHeight / 2.0f);

	for (FTargetCandidate& Candidate : Candidates)
	{
		FVector ActorPos = UCGameFunctionLibrary::GetActorCenterPoint(Candidate.Actor);
		float DistFromCenter = FVector2D::Distance(Candidate.ScreenPosition, ScreenCenter) / (ViewportWidth * 0.5f); // 计算离屏幕中心的距离并做归一化
		float DistFromPlayer = FVector::Distance(OwningPlayer->GetActorLocation(), ActorPos) / SearchRadius;        // 计算离玩家的距离并做归一化
		Candidate.TotalScore = (DistFromCenter * ScreenCenterWeight) + (DistFromPlayer * (1.0f - ScreenCenterWeight));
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
			UE_LOG(LogTemp, Warning, TEXT("[LOCK-DBG] SetLockOn(true): NO candidate (radius=%.0f, owner=%s)"),
				LockedSearchRadius, *GetNameSafe(GetOwner()));
			bIsLocked = false;
			AActor* OldTarget = CurLockedTarget;
			CurLockedTarget = nullptr;
			bEnableCameraTracking = false;
			PendingSwitchInput = FVector2D::ZeroVector;
			if (OldTarget != nullptr)
			{
				OnLockedTargetChanged.Broadcast(nullptr, OldTarget);
			}
			return;
		}

	//	UE_LOG(LogTemp, Display, TEXT("Found best target: %s"), *NewTarget->GetName());
	}

	AActor* OldTarget = CurLockedTarget;
	// 客户端与服务端均立即更新本地状态（客户端预测/本地即时生效）
	bIsLocked = Value;
	CurLockedTarget = NewTarget;
	TargetValidationTimer = 0.0f;
	LostTargetTime = 0.0f;
	PendingSwitchInput = FVector2D::ZeroVector;
	bEnableCameraTracking = Value;
	UE_LOG(LogTemp, Warning, TEXT("[LOCK-DBG] SetLockOn(%d): target=%s"),
		Value ? 1 : 0, NewTarget ? *NewTarget->GetName() : TEXT("None"));
	OnLockStateChanged.Broadcast(bIsLocked);
	if (OldTarget != CurLockedTarget)
	{
		OnLockedTargetChanged.Broadcast(CurLockedTarget, OldTarget);
	}

	// 客户端发送RPC同步给服务端
	if (!GetOwner()->HasAuthority())
	{
		ServerSetLockOn(Value, NewTarget);
	}
}

void UCLockedTargetComponent::ServerSetLockOn_Implementation(bool bNewLocked, AActor* NewTarget)
{
	const ACBaseCharacter* Character = Cast<ACBaseCharacter>(OwnerCharacter);
	if (bNewLocked && Character && !Character->GetAlive())
	{
		return;
	}

	AActor* OldTarget = CurLockedTarget;
	bIsLocked = bNewLocked;
	CurLockedTarget = bNewLocked ? NewTarget : nullptr;
	bEnableCameraTracking = bNewLocked;
	OnLockStateChanged.Broadcast(bIsLocked);
	if (OldTarget != CurLockedTarget)
	{
		OnLockedTargetChanged.Broadcast(CurLockedTarget, OldTarget);
	}
}

void UCLockedTargetComponent::LookAtLockedTarget(float DeltaTime)
{
	if (!bEnableCameraTracking)
		return;

	//UE_LOG(LogTemp,Display,TEXT("LookAtLockedTarget: bIsLocked=%d, CurLockedTarget=%s"), bIsLocked, CurLockedTarget ? *CurLockedTarget->GetName() : TEXT("None"));

	if (!bIsLocked || !CurLockedTarget || !OwnerCharacter)
		return;

	//只在本地控制端执行
	if (!OwnerCharacter->IsLocallyControlled()) return;

	if (!OwnerCharacter->GetController())
		return;

	const FVector OwnerLocation = OwnerCharacter->GetActorLocation();
	FVector TargetLocation = UCGameFunctionLibrary::GetActorCenterPoint(CurLockedTarget);
	const FRotator CurrentRot = OwnerCharacter->GetController()->GetControlRotation();
	const double Dist2D = FVector::Dist2D(OwnerLocation, TargetLocation);

	// 极近距离（贴身/翻滚穿裆/Boss 跃砸落头顶）：冻结 Yaw 防止 180° 甩镜，仅把 Pitch 维持在安全俯角内不钻地
	if (Dist2D < static_cast<double>(LockOnMinTrackingDistance))
	{
		const float SafePitch = FMath::Clamp(
			static_cast<float>(FRotator::NormalizeAxis(CurrentRot.Pitch)), MinLockedPitch, MaxLockedPitch);
		const FRotator SafeTargetRot(SafePitch, CurrentRot.Yaw, 0.0f);
		const FRotator NewRot = FMath::RInterpTo(CurrentRot, SafeTargetRot, DeltaTime, TurnInterpSpeed);
		OwnerCharacter->GetController()->SetControlRotation(NewRot);
		return;
	}

	// 限制目标高度相对玩家的纵向差值，且贴近时平滑衰减向上偏移，避免大型或起跳 Boss 把镜头拉成大仰角压进脚底
	float DeltaZ = FMath::Clamp(
		static_cast<float>(TargetLocation.Z - OwnerLocation.Z),
		-LockOnMaxTargetDownOffset,
		LockOnMaxTargetUpOffset);
	if (DeltaZ > 0.0f)
	{
		const double FadeStart = static_cast<double>(LockOnMinTrackingDistance);
		const double FadeEnd = FMath::Max(FadeStart + 1.0, 450.0);
		const float CloseUpFade = static_cast<float>(FMath::GetMappedRangeValueClamped(
			FVector2D(FadeStart, FadeEnd),
			FVector2D(0.0, 1.0),
			Dist2D));
		DeltaZ *= CloseUpFade;
	}
	TargetLocation.Z = OwnerLocation.Z + DeltaZ;

	const FRotator LookAtRot = UKismetMathLibrary::FindLookAtRotation(OwnerLocation, TargetLocation);
	const float DesiredPitch = FMath::Clamp(
		static_cast<float>(FRotator::NormalizeAxis(LookAtRot.Pitch)) + LockedPitchOffset,
		MinLockedPitch,
		MaxLockedPitch);

	const FRotator TargetRot(DesiredPitch, LookAtRot.Yaw, 0.0f);
	const FRotator NewRot = FMath::RInterpTo(CurrentRot, TargetRot, DeltaTime, TurnInterpSpeed);
	OwnerCharacter->GetController()->SetControlRotation(NewRot);

}

void UCLockedTargetComponent::SwitchTarget(FVector2D StickInput, float SearchRadius) // Direction: >0 右切, <0 左切
{
	if (!CurLockedTarget || StickInput.IsNearlyZero() || !GetWorld()) return;

	const float CurrentTime = GetWorld()->GetTimeSeconds();
	if (CurrentTime - LastSwitchTargetTime < SwitchTargetCooldown)//防止每帧调用
	{
		return;
	}

	AActor* NewTarget = GetBestSwitchTarget(StickInput, SearchRadius);
	if (NewTarget && NewTarget != CurLockedTarget)
	{
		LastSwitchTargetTime = CurrentTime;
		AActor* OldTarget = CurLockedTarget;
		CurLockedTarget = NewTarget;
		OnLockedTargetChanged.Broadcast(CurLockedTarget, OldTarget);

		if (!GetOwner()->HasAuthority())
		{
			ServerSwitchTarget(NewTarget);
		}
	}
}

void UCLockedTargetComponent::DoSwitchTarget(FVector2D StickInput)
{
	if (!OwnerCharacter) return;

	SwitchTarget(StickInput, LockedSearchRadius);
}

void UCLockedTargetComponent::AccumulateSwitchInput(const FVector2D& Delta)
{
	if (!GetWorld()) return;

	// 未锁定（含刚被自动解锁）：清空累积，避免残留输入跨锁定状态误触发
	if (!bIsLocked)
	{
		PendingSwitchInput = FVector2D::ZeroVector;
		return;
	}

	PendingSwitchInput += Delta;

	// 未达生效阈值（基准阈值 / 玩家灵敏度倍率）：继续累积等下一帧（衰减由 TickComponent 按帧执行）
	if (PendingSwitchInput.Size() < SwitchInputThreshold / SwitchSensitivityScale) return;

	// 冷却期内不消费也不触发：持续拖动会在冷却结束的瞬间用当前累积方向切一次（与手柄按住循环节奏一致）
	const float CurrentTime = GetWorld()->GetTimeSeconds();
	if (CurrentTime - LastSwitchTargetTime < SwitchTargetCooldown) return;

	// 达标且冷却结束：以整段累积向量做方向（比单帧增量方向稳定得多，斜向甩动不会误判成正交方向）
	DoSwitchTarget(PendingSwitchInput);
	PendingSwitchInput = FVector2D::ZeroVector; // 消费掉本次甩动，下一次切换需重新累积
}

void UCLockedTargetComponent::SetEnableCameraTracking(bool bEnable)
{
	bEnableCameraTracking = bEnable;
}

AActor* UCLockedTargetComponent::GetBestSwitchTarget(FVector2D StickInput, float SearchRadius)
{
	if (!CurLockedTarget || !OwnerCharacter)
		return nullptr;
	TArray<FTargetCandidate> Candidates{};

	Candidates = UCGameFunctionLibrary::GetValidTargetCandidates(GetOwner(), SearchRadius);

	APlayerController* PC = ResolveOwningPlayerController(OwnerCharacter);
	if (PC == nullptr) return nullptr;

	FVector2D CurrentScreenPos;
	if (!PC->ProjectWorldLocationToScreen(UCGameFunctionLibrary::GetActorCenterPoint(CurLockedTarget), CurrentScreenPos))
		return nullptr;

	// 归一化输入方向 (注意：屏幕 Y 轴向下为正，如果输入向上是 Y=1，需要取反或适配)
	FVector2D TargetDir = StickInput.GetSafeNormal();
	TargetDir.Y *= -1.0f; // 适配屏幕坐标系：将输入的“上”对应到屏幕坐标的减小

	AActor* BestActor = nullptr;
	float BestScore = -FLT_MAX; // 寻找一致性最高的目标

	for (const FTargetCandidate& Candidate : Candidates)
	{
		if (Candidate.Actor == CurLockedTarget) continue;

		// 计算从当前目标指向候选目标的屏幕向量
		FVector2D VecToCandidate = (Candidate.ScreenPosition - CurrentScreenPos);
		float Distance = VecToCandidate.Size();
		FVector2D DirToCandidate = VecToCandidate.GetSafeNormal();

		// 1. 方向一致性 (Dot Product)
		// 结果为 1 表示完全符合输入方向，结果为 0 表示垂直，负数表示方向相反
		float CosSim = FVector2D::DotProduct(TargetDir, DirToCandidate);

		// 2. 筛选：只考虑在输入方向大致 90 度范围内的目标 (Cos > 0.5)
		if (CosSim > 0.5f)
		{
			// 3. 综合评分算法
			// 权重 A: 方向越正分越高
			// 权重 B: 距离越近分越高 (使用归一化距离减小干扰)
			float DistanceWeight = 1.0f - FMath::Clamp(Distance / 1000.f, 0.0f, 1.0f);

			// 最终得分 = 方向契合度 * 距离权重
			// 这样能排除 (Elimination) 掉虽然在方向上但远得离谱的目标
			float Score = CosSim + (DistanceWeight * 0.5f);

			if (Score > BestScore)
			{
				BestScore = Score;
				BestActor = Candidate.Actor;
			}
		}
	}

	return BestActor;
}
void UCLockedTargetComponent::OnRep_IsLocked()
{
	bEnableCameraTracking = bIsLocked;
	OnLockStateChanged.Broadcast(bIsLocked);
}

void UCLockedTargetComponent::OnRep_CurLockedTarget(AActor* OldTarget)
{
	OnLockedTargetChanged.Broadcast(CurLockedTarget, OldTarget);
}

void UCLockedTargetComponent::ServerSwitchTarget_Implementation(AActor* NewTarget)
{
	const ACBaseCharacter* Character = Cast<ACBaseCharacter>(OwnerCharacter);
	if (!bIsLocked || (Character && !Character->GetAlive()))
	{
		return;
	}

	AActor* OldTarget = CurLockedTarget;
	CurLockedTarget = NewTarget;
	if (OldTarget != CurLockedTarget)
	{
		OnLockedTargetChanged.Broadcast(CurLockedTarget, OldTarget);
	}
}
