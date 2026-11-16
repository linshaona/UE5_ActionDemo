// make by linshao

#include "Utils/CGameFunctionLibrary.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystem/GameplayEffect/CSetAttackMode.h"
#include "AbilitySystem/Abilities/Player/CNormalAttack.h"
#include "AbilitySystem/Abilities/Player/CHeavyAttack.h"
#include "AbilitySystem/Abilities/Player/CWaveAttack.h"
#include "AudioMixerBlueprintLibrary.h"
#include "KismetAnimationLibrary.h"
#include "Chaos/Convex.h"
#include "Character/CPlayerCharacter.h"
#include "Components/CLockedTargetComponent.h"
#include "MotionWarpingComponent.h"
#include "DSP/LoudnessAnalyzer.h"
#include "Engine/Engine.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PawnMovementComponent.h"
#include "Kismet/KismetMathLibrary.h"
#include "Network/CGameState.h"
#include "Player/CPlayerState.h"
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

int32 UCGameFunctionLibrary::GetActorTeamId(const AActor* Actor)
{
	if (!Actor) return -1;

	// 敌人阵营恒为 1
	if (Actor->ActorHasTag(EnemyTag)) return 1;

	// 玩家 Pawn：经 PlayerState 取队伍号（ASC 的 OwnerActor 也是 PlayerState，一并兼容）
	if (const APawn* Pawn = Cast<APawn>(Actor))
	{
		if (const ACPlayerState* PS = Pawn->GetPlayerState<ACPlayerState>())
		{
			return PS->GetTeamId();
		}
	}
	if (const ACPlayerState* PS = Cast<ACPlayerState>(Actor))
	{
		return PS->GetTeamId();
	}

	return -1;
}

EMatchMode UCGameFunctionLibrary::GetMatchMode(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine && WorldContextObject ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const ACGameState* MatchGS = World ? World->GetGameState<ACGameState>() : nullptr;
	return MatchGS ? MatchGS->GetMatchMode() : EMatchMode::Single;
}

bool UCGameFunctionLibrary::IsMultiplayerMatch(const UObject* WorldContextObject)
{
	return GetMatchMode(WorldContextObject) != EMatchMode::Single;
}

bool UCGameFunctionLibrary::CanDamage(const AActor* Source, const AActor* Target)
{
	if (!Source || !Target) return false;

	// Boss 入场 CG 硬闸：演出期间伤害判定整体拒绝（技能侧同闸见 UCBaseAbility::CanActivateAbility）
	if (const UWorld* DamageWorld = Source->GetWorld())
	{
		if (const ACGameState* MatchGS = DamageWorld->GetGameState<ACGameState>())
		{
			if (MatchGS->GetMatchPhase() == EMatchPhase::BossIntro)
			{
				return false;
			}
		}
	}

	// 区域预置敌人的待战硬闸：待战目标不可被提前击杀，待战来源也不得提前造成伤害
	auto HasAwaitBattleTag = [](const AActor* Actor) -> bool
	{
		const IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(Actor);
		const UAbilitySystemComponent* ASC = ASI ? ASI->GetAbilitySystemComponent() : nullptr;
		return ASC && ASC->HasMatchingGameplayTag(CTags::Status::AwaitBattle);
	};

	if (HasAwaitBattleTag(Source) || HasAwaitBattleTag(Target))
	{
		return false;
	}

	// 敌方角色在所有对局模式下均为同阵营。
	if (Source->ActorHasTag(EnemyTag) && Target->ActorHasTag(EnemyTag))
	{
		return false;
	}

	// 单机/无对局状态放行其余组合；联机对局继续按队伍过滤。
	if (GetMatchMode(Source) == EMatchMode::Single)
	{
		return true;
	}

	// 协作玩家同属 0 队；PvP 玩家仅跨队可伤。
	const int32 SourceTeam = GetActorTeamId(Source);
	const int32 TargetTeam = GetActorTeamId(Target);
	if (SourceTeam < 0 || TargetTeam < 0)
	{
		return true;
	}
	return SourceTeam != TargetTeam;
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

	// 进行 overlap 检测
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
	PC->GetViewportSize(ViewportWidth, ViewportHeight); // 将屏幕转换为二维坐标

	// PvP 对局状态下允许锁定敌方玩家（双方 Pawn 胶囊对 ECC_Enemy 扫掠默认 Overlap 返回，这里按队伍放行）
	const ACGameState* MatchGS = OwningPlayer->GetWorld()->GetGameState<ACGameState>();
	const bool bPvPLockOn = MatchGS && MatchGS->GetMatchMode() == EMatchMode::PvP;

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Actor = Overlap.GetActor();
		if (!Actor) continue;

		bool bIsValidCandidate = Actor->ActorHasTag(EnemyTag);
		if (!bIsValidCandidate && bPvPLockOn)
		{
			bIsValidCandidate = CanDamage(OwningPlayer, Actor);
		}
		if (!bIsValidCandidate) continue;

		FVector2D ScreenPos;
		FVector ActorPos = UCGameFunctionLibrary::GetActorCenterPoint(Actor);
		if (PC->ProjectWorldLocationToScreen(ActorPos, ScreenPos))
		{
			if (ScreenPos.X >= 0 && ScreenPos.Y >= 0 && ScreenPos.X < ViewportWidth && ScreenPos.Y < ViewportHeight)
			{
				// 获取相机，进行射线检测，判断是否有阻挡
				FHitResult Hit;
				FVector CameraLoc;
				FRotator CameraRot;
				PC->GetPlayerViewPoint(CameraLoc, CameraRot);

				FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(TargetingTrace), true, OwningPlayer);

				// 在 visiblity 上进行 line 射线检测, 前者返回 bool 类型，检测到的对象存放在 Hit 中
				if (!OwningPlayer->GetWorld()->LineTraceSingleByChannel(Hit, CameraLoc, ActorPos, ECC_Visibility, TraceParams)
					|| Hit.GetActor() == Actor)
				{
					Candidates.Add(FTargetCandidate(Actor, 0.0f, ScreenPos));
				}
			}
		}
	}

	// LOCK-DBG：候选漏斗计数——overlap 命中数 vs 最终通过（Enemy 标签 + 屏幕内 + 可见）的数量
	UE_LOG(LogTemp, Warning, TEXT("[LOCK-DBG] Candidates: overlap=%d -> valid=%d (radius=%.0f, pvp=%d)"),
		Overlaps.Num(), Candidates.Num(), SearchRadius, bPvPLockOn ? 1 : 0);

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
	// 向量点乘 a·b=|a||b|cos<a,b> 其中若a,b为单位向量，则有a·b=cos<a,b>,可以计算相对方向
	const float Dot = FVector::DotProduct(TargetForward, ToInstigator);
	if (Dot < -0.5f)
	{
		return ECustomDirection::B_180;
	}

	if (Dot < 0.5f)
	{
		// 叉乘 axb=|a||b|sin<a,b>
		const FVector Cross = FVector::CrossProduct(TargetForward, ToInstigator);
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
		default:                       return FName(TEXT("None"));
	}
}

float UCGameFunctionLibrary::GetForwardDirection(const ACharacter* Character)
{
	if (!Character)
		return 181.0f;

	if (!Character->GetCharacterMovement())
		return 181.0f;

	const FVector CurGroundAcceleration = FVector(1.0f, 1.0f, 0.0f) * Character->GetCharacterMovement()->GetCurrentAcceleration();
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

void UCGameFunctionLibrary::SetAttackMode(UAbilitySystemComponent* ASC, int32 NewMode)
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
	if (!Character) return FRotator::ZeroRotator;

	const FRotator CharacterRotation = Character->GetActorRotation();

	// 1. 若处于锁定状态，优先直接对准锁定的敌人
	if (UCLockedTargetComponent* LockComp = Character->FindComponentByClass<UCLockedTargetComponent>())
	{
		if (LockComp->GetLocked() && LockComp->GetCurLockedTarget())
		{
			const FVector CharLoc = Character->GetActorLocation();
			const FVector EnemyLoc = LockComp->GetCurLockedTarget()->GetActorLocation();
			const FVector DirToEnemy = (EnemyLoc - CharLoc).GetSafeNormal2D();
			if (!DirToEnemy.IsNearlyZero())
			{
				return DirToEnemy.Rotation();
			}
		}
	}

	// 2. 非锁定状态下：获取玩家推摇杆的视角方向向量 (GetForwardDirectionVector)
	const FVector InputDir = GetForwardDirectionVector(Character);
	if (!InputDir.IsNearlyZero())
	{
		return InputDir.Rotation();
	}

	// 3. 若无摇杆输入，保持角色当前朝向
	return CharacterRotation;
}

void UCGameFunctionLibrary::UpdateCombatMotionWarpTarget(
	ACPlayerCharacter* Character,
	FName WarpTargetName,
	float MaxWarpDistance,
	float TargetOffsetDistance)
{
	if (!Character) return;

	UMotionWarpingComponent* MWComp = Character->FindComponentByClass<UMotionWarpingComponent>();
	if (!MWComp) return;

	// 1. 检查是否存在锁定的敌方目标
	if (UCLockedTargetComponent* LockComp = Character->FindComponentByClass<UCLockedTargetComponent>())
	{
		if (LockComp->GetLocked() && LockComp->GetCurLockedTarget())
		{
			HandleLockedWarpTarget(
				Character,
				MWComp,
				LockComp->GetCurLockedTarget(),
				WarpTargetName,
				MaxWarpDistance,
				TargetOffsetDistance
			);
			return;
		}
	}

	// 2. 未锁定目标：直接移除 CombatTarget，完全释放 Root Motion 原生位移
	HandleUnlockedWarpTarget(
		Character,
		MWComp,
		WarpTargetName
	);
}

void UCGameFunctionLibrary::HandleLockedWarpTarget(
	ACPlayerCharacter* Character,
	UMotionWarpingComponent* MWComp,
	AActor* LockedActor,
	FName WarpTargetName,
	float MaxWarpDistance,
	float TargetOffsetDistance)
{
	if (!Character || !MWComp || !LockedActor) return;

	const FVector CharLoc = Character->GetActorLocation();
	const FVector EnemyLoc = LockedActor->GetActorLocation();
	const float Dist2D = FVector::Dist2D(CharLoc, EnemyLoc);
	const FVector DirToEnemy = (EnemyLoc - CharLoc).GetSafeNormal2D();
	const FRotator TargetRotation = DirToEnemy.Rotation();

	// 锁定状态下：仅在 MaxWarpDistance 内启用位移吸附；超距则移除 WarpTarget，保留原生 Root Motion（转向由蒙太奇 ANS_RotateCharacter 接管）
	if (Dist2D <= MaxWarpDistance)
	{
		// 已贴脸（Dist2D <= TargetOffsetDistance）：不往回算身前落点，保持当前位置仅对齐朝向，避免往后倒拽
		if (Dist2D <= TargetOffsetDistance)
		{
			MWComp->AddOrUpdateWarpTargetFromLocationAndRotation(WarpTargetName, CharLoc, TargetRotation);
		}
		else
		{
			const FVector DirToChar = (CharLoc - EnemyLoc).GetSafeNormal2D();
			FVector TargetLocation = EnemyLoc + DirToChar * TargetOffsetDistance;
			TargetLocation.Z = CharLoc.Z;
			MWComp->AddOrUpdateWarpTargetFromLocationAndRotation(WarpTargetName, TargetLocation, TargetRotation);
		}
	}
	else
	{
		MWComp->RemoveWarpTarget(WarpTargetName);
	}
}

void UCGameFunctionLibrary::HandleUnlockedWarpTarget(
	ACPlayerCharacter* Character,
	UMotionWarpingComponent* MWComp,
	FName WarpTargetName)
{
	if (!Character || !MWComp) return;

	// 非锁定状态下：直接移除 CombatTarget，让动画原生 Root Motion 100% 自由位移，绝不锁死！
	// 转向完全由蒙太奇中的 UCRotateCharacter (AnimNotifyState) 平滑接管
	MWComp->RemoveWarpTarget(WarpTargetName);
}

UCGameFunctionLibrary::FCombatWarpParams UCGameFunctionLibrary::ResolveCombatWarpParams(AActor* Character)
{
	FCombatWarpParams Result;
	if (!Character) return Result;

	UAbilitySystemComponent* ASC = nullptr;
	if (const IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(Character))
	{
		ASC = ASI->GetAbilitySystemComponent();
	}
	if (!ASC)
	{
		ASC = Character->FindComponentByClass<UAbilitySystemComponent>();
	}
	if (!ASC) return Result;

	// 多个攻击 GA 同时激活时（连段重叠/取消旧招是本项目有意设计）按具体度优先：蓄力重击 > 剑气连段 > 普攻
	const UCHeavyAttack* BestHeavy = nullptr;
	const UCWaveAttack* BestWave = nullptr;
	const UCNormalAttack* BestNormal = nullptr;

	// 技能表兜底候选：角色身上学到的攻击 GA（当前一技未放时用它画圈，便于站立调参预览）
	const UCHeavyAttack* GivenHeavy = nullptr;
	const UCWaveAttack* GivenWave = nullptr;
	const UCNormalAttack* GivenNormal = nullptr;

	for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
	{
		// 非实例化 GA 没有 instance，退回类默认对象取配置值
		const UGameplayAbility* Instance = Spec.GetPrimaryInstance();
		if (!Instance)
		{
			Instance = Spec.Ability.Get();
		}
		if (!Instance) continue;

		if (const UCHeavyAttack* Heavy = Cast<UCHeavyAttack>(Instance))
		{
			if (Spec.IsActive()) BestHeavy = Heavy; else GivenHeavy = Heavy;
		}
		else if (const UCWaveAttack* Wave = Cast<UCWaveAttack>(Instance))
		{
			if (Spec.IsActive()) BestWave = Wave; else GivenWave = Wave;
		}
		else if (const UCNormalAttack* Normal = Cast<UCNormalAttack>(Instance))
		{
			if (Spec.IsActive()) BestNormal = Normal; else GivenNormal = Normal;
		}
	}

	// 先取激活中的（真实决定这一招收招落点的就是它）；没有技能在放则回退技能表配置
	const UCNormalAttack* PickedNormal = BestNormal;
	const UCWaveAttack* PickedWave = BestWave;
	const UCHeavyAttack* PickedHeavy = BestHeavy;
	bool bFromActive = true;

	if (!PickedNormal && !PickedWave && !PickedHeavy)
	{
		bFromActive = false;
		// 兜底优先级：普攻 > 剑气连段 > 蓄力重击（普攻是最常用的调参照）
		PickedNormal = GivenNormal;
		PickedWave = PickedNormal ? nullptr : GivenWave;
		PickedHeavy = (PickedNormal || PickedWave) ? nullptr : GivenHeavy;
	}

	auto Fill = [&Result](const FString& InName, const bool InEnabled, const FName& InTarget, const float InMax, const float InOffset)
	{
		Result.SourceName = InName;
		Result.bWarpingEnabled = InEnabled;
		Result.WarpTargetName = InTarget;
		Result.MaxWarpDistance = InMax;
		Result.TargetOffsetDistance = InOffset;
	};

	if (PickedHeavy)
	{
		Fill(PickedHeavy->GetClass()->GetName(), PickedHeavy->IsCombatMotionWarpingEnabled(),
			PickedHeavy->GetCombatWarpTargetName(), PickedHeavy->GetCombatMaxWarpDistance(),
			PickedHeavy->GetCombatWarpTargetOffset());
	}
	else if (PickedWave)
	{
		Fill(PickedWave->GetClass()->GetName(), PickedWave->IsCombatMotionWarpingEnabled(),
			PickedWave->GetCombatWarpTargetName(), PickedWave->GetCombatMaxWarpDistance(),
			PickedWave->GetCombatWarpTargetOffset());
	}
	else if (PickedNormal)
	{
		Fill(PickedNormal->GetClass()->GetName(), PickedNormal->IsCombatMotionWarpingEnabled(),
			PickedNormal->GetCombatWarpTargetName(), PickedNormal->GetCombatMaxWarpDistance(),
			PickedNormal->GetCombatWarpTargetOffset());
	}

	Result.bFromActiveAbility = bFromActive;
	Result.bResolvedFromAbility = (PickedHeavy || PickedWave || PickedNormal);
	return Result;
}
