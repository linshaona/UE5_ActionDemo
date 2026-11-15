// make by linshao

#include "Utils/CDebugActor.h"
#include "Character/CPlayerCharacter.h"
#include "Character/CBaseCharacter.h"
#include "Character/CBaseEnemyCharacter.h"
#include "Components/CCharacterMovementComponent.h"
#include "Components/CLockedTargetComponent.h"
#include "Components/CCombatComponent.h"
#include "Components/CMotionWarpingComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Gameobjects/CSwrdWaveActor.h"
#include "AbilitySystem/CAbilitySystemComponent.h"
#include "AbilitySystem/CBaseAttributeSet.h"
#include "AbilitySystem/CPlayerAttributeSet.h"
#include "Utils/CGameFunctionLibrary.h"
#include "Utils/UCustomDefinition.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "DrawDebugHelpers.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "MotionWarpingComponent.h"
#include "RootMotionModifier.h"
#include "EngineUtils.h"

TWeakObjectPtr<ACDebugActor> ACDebugActor::ActiveDebugActorInstance = nullptr;

ACDebugActor::ACDebugActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;

	// 设置为非隐藏 Actor（负责调试绘制与信息显示）
	SetActorHiddenInGame(false);
	bReplicates = false;
}

void ACDebugActor::BeginPlay()
{
	Super::BeginPlay();

	ActiveDebugActorInstance = this;
}

void ACDebugActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ActiveDebugActorInstance.Get() == this)
	{
		ActiveDebugActorInstance = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

ACDebugActor* ACDebugActor::GetDebugActor(const UObject* WorldContextObject)
{
	if (ActiveDebugActorInstance.IsValid())
	{
		return ActiveDebugActorInstance.Get();
	}

	if (WorldContextObject && WorldContextObject->GetWorld())
	{
		return Cast<ACDebugActor>(UGameplayStatics::GetActorOfClass(WorldContextObject->GetWorld(), ACDebugActor::StaticClass()));
	}

	return nullptr;
}

bool ACDebugActor::IsSwordWaveDebugActive(const UObject* WorldContextObject)
{
	if (ACDebugActor* DebugActor = GetDebugActor(WorldContextObject))
	{
		return DebugActor->bEnableDebug && DebugActor->bDebugSwordWave;
	}

	return false;
}

bool ACDebugActor::IsAttackTraceDebugActive(const UObject* WorldContextObject)
{
	if (ACDebugActor* DebugActor = GetDebugActor(WorldContextObject))
	{
		return DebugActor->bEnableDebug && DebugActor->bDebugAttackTrace;
	}

	return false;
}

float ACDebugActor::GetAttackTraceDebugDuration(const UObject* WorldContextObject, float DefaultDuration)
{
	if (ACDebugActor* DebugActor = GetDebugActor(WorldContextObject))
	{
		if (DebugActor->bEnableDebug && DebugActor->bDebugAttackTrace)
		{
			return DebugActor->AttackTraceDrawDuration;
		}
	}

	return DefaultDuration;
}

void ACDebugActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bEnableDebug)
	{
		return;
	}

#if UE_BUILD_SHIPPING
	if (bDevelopmentOnly)
	{
		return;
	}
#endif

	// 处理刷新频率
	if (UpdateInterval > 0.0f)
	{
		ElapsedTimeSinceUpdate += DeltaTime;
		if (ElapsedTimeSinceUpdate < UpdateInterval)
		{
			return;
		}
		ElapsedTimeSinceUpdate = 0.0f;
	}

	AActor* Target = GetResolvedTargetActor();
	if (!Target)
	{
		return;
	}

	ResetScreenMessageCounter();

	if (bDrawOnScreen)
	{
		AddFormattedScreenMessage(FString::Printf(TEXT("=== [ActionDemo Debug System: %s] ==="), *Target->GetName()), FColor::Cyan);
	}

	// 1. 移动系统调试
	if (bDebugMovement)
	{
		DrawMovementDebug(Target, DeltaTime);
	}

	// 2. 目标锁定系统调试
	if (bDebugLockOn)
	{
		DrawLockOnDebug(Target, DeltaTime);
	}

	// 3. GAS 属性与标签调试
	if (bDebugGAS)
	{
		DrawGASDebug(Target, DeltaTime);
	}

	// 4. 战斗与连段系统调试
	if (bDebugCombat)
	{
		DrawCombatDebug(Target, DeltaTime);
	}

	// 5. 动作对齐与吸附锁定调试
	if (bDebugMotionWarping)
	{
		DrawMotionWarpingDebug(Target, DeltaTime);
	}

	// 6. 武器攻击轨迹扫掠调试
	if (bDebugAttackTrace)
	{
		DrawAttackTraceDebug(Target, DeltaTime);
	}

	// 7. 剑气与弹道调试
	if (bDebugSwordWave)
	{
		DrawSwordWaveDebug(Target, DeltaTime);
	}

	// 8. 蓝图自定义事件扩展
	if (bDebugCustomBlueprint)
	{
		OnDrawCustomDebug(Target, DeltaTime);
	}
}

void ACDebugActor::ResetScreenMessageCounter()
{
	CurrentMessageKey = ScreenMessageKeyOffset;
}

void ACDebugActor::AddFormattedScreenMessage(const FString& Message, const FColor& Color)
{
	if (GEngine && bDrawOnScreen)
	{
		GEngine->AddOnScreenDebugMessage(CurrentMessageKey++, ScreenMessageDuration, Color, Message);
	}
}

AActor* ACDebugActor::GetResolvedTargetActor() const
{
	if (IsValid(ExplicitTargetActor))
	{
		return ExplicitTargetActor;
	}

	return UGameplayStatics::GetPlayerCharacter(this, 0);
}

ACPlayerCharacter* ACDebugActor::GetTargetPlayerCharacter() const
{
	return Cast<ACPlayerCharacter>(GetResolvedTargetActor());
}

UAbilitySystemComponent* ACDebugActor::GetTargetASC() const
{
	AActor* Target = GetResolvedTargetActor();
	if (!Target) return nullptr;

	if (const IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(Target))
	{
		return ASI->GetAbilitySystemComponent();
	}
	return Target->FindComponentByClass<UAbilitySystemComponent>();
}

UCCombatComponent* ACDebugActor::GetTargetCombatComponent() const
{
	AActor* Target = GetResolvedTargetActor();
	return Target ? Target->FindComponentByClass<UCCombatComponent>() : nullptr;
}

UCLockedTargetComponent* ACDebugActor::GetTargetLockedComponent() const
{
	AActor* Target = GetResolvedTargetActor();
	return Target ? Target->FindComponentByClass<UCLockedTargetComponent>() : nullptr;
}

void ACDebugActor::ToggleDebugModule(EDebugModuleType ModuleType)
{
	switch (ModuleType)
	{
	case EDebugModuleType::All:
		bEnableDebug = !bEnableDebug;
		break;
	case EDebugModuleType::Movement:
		bDebugMovement = !bDebugMovement;
		break;
	case EDebugModuleType::LockOn:
		bDebugLockOn = !bDebugLockOn;
		break;
	case EDebugModuleType::GAS:
		bDebugGAS = !bDebugGAS;
		break;
	case EDebugModuleType::Combat:
		bDebugCombat = !bDebugCombat;
		break;
	case EDebugModuleType::MotionWarping:
		bDebugMotionWarping = !bDebugMotionWarping;
		break;
	case EDebugModuleType::AttackTrace:
		bDebugAttackTrace = !bDebugAttackTrace;
		break;
	case EDebugModuleType::SwordWave:
		bDebugSwordWave = !bDebugSwordWave;
		break;
	case EDebugModuleType::CustomBlueprint:
		bDebugCustomBlueprint = !bDebugCustomBlueprint;
		break;
	default:
		break;
	}
}

void ACDebugActor::SetDebugModuleEnabled(EDebugModuleType ModuleType, bool bEnabled)
{
	switch (ModuleType)
	{
	case EDebugModuleType::All:
		bEnableDebug = bEnabled;
		break;
	case EDebugModuleType::Movement:
		bDebugMovement = bEnabled;
		break;
	case EDebugModuleType::LockOn:
		bDebugLockOn = bEnabled;
		break;
	case EDebugModuleType::GAS:
		bDebugGAS = bEnabled;
		break;
	case EDebugModuleType::Combat:
		bDebugCombat = bEnabled;
		break;
	case EDebugModuleType::MotionWarping:
		bDebugMotionWarping = bEnabled;
		break;
	case EDebugModuleType::AttackTrace:
		bDebugAttackTrace = bEnabled;
		break;
	case EDebugModuleType::SwordWave:
		bDebugSwordWave = bEnabled;
		break;
	case EDebugModuleType::CustomBlueprint:
		bDebugCustomBlueprint = bEnabled;
		break;
	default:
		break;
	}
}

void ACDebugActor::PrintScreenDebug(const FString& Section, const FString& Key, const FString& Value, FColor Color)
{
	AddFormattedScreenMessage(FString::Printf(TEXT("[%s] %s: %s"), *Section, *Key, *Value), Color);
}

void ACDebugActor::DrawDebugDirectionArrow(const FVector& StartLocation, const FVector& Direction, float Length, FColor Color, const FString& Label)
{
	if (!GetWorld() || !bDraw3DWorld || Direction.IsNearlyZero()) return;

	const FVector EndLocation = StartLocation + Direction.GetSafeNormal() * Length;
	DrawDebugDirectionalArrow(GetWorld(), StartLocation, EndLocation, DebugArrowSize, Color, false, -1.0f, 0, DebugLineThickness);

	if (!Label.IsEmpty())
	{
		DrawDebugString(GetWorld(), EndLocation + FVector(0.0f, 0.0f, 15.0f), Label, nullptr, Color, 0.0f, true, 1.1f);
	}
}

void ACDebugActor::DrawDebugGroundCircle(const FVector& CenterLocation, float Radius, FColor Color, int32 Segments)
{
	if (!GetWorld() || !bDraw3DWorld || Radius <= 0.0f) return;

	DrawDebugCircle(GetWorld(), CenterLocation, Radius, Segments, Color, false, -1.0f, 0, DebugLineThickness, FVector(0, 1, 0), FVector(1, 0, 0), false);
}

void ACDebugActor::DrawDebugTargetIndicator(AActor* Target, const FString& HeaderText, FColor Color, float SphereRadius)
{
	if (!GetWorld() || !bDraw3DWorld || !IsValid(Target)) return;

	const FVector HeadLoc = Target->GetActorLocation() + FVector(0.0f, 0.0f, 100.0f);
	DrawDebugSphere(GetWorld(), HeadLoc, SphereRadius, 12, Color, false, -1.0f, 0, DebugLineThickness);

	if (!HeaderText.IsEmpty())
	{
		DrawDebugString(GetWorld(), HeadLoc + FVector(0.0f, 0.0f, SphereRadius + 15.0f), HeaderText, nullptr, Color, 0.0f, true, 1.2f);
	}
}

// -------------------------------------------------------------
// 1. 移动系统调试实现
// -------------------------------------------------------------
void ACDebugActor::DrawMovementDebug(AActor* Target, float DeltaTime)
{
	ACharacter* TargetChar = Cast<ACharacter>(Target);
	if (!TargetChar) return;

	UCharacterMovementComponent* CMC = TargetChar->GetCharacterMovement();
	ACPlayerCharacter* PlayerChar = Cast<ACPlayerCharacter>(TargetChar);

	const FVector Velocity = TargetChar->GetVelocity();
	const float Speed2D = Velocity.Size2D();
	const float SpeedZ = Velocity.Z;
	const FVector CenterLoc = UCGameFunctionLibrary::GetActorCenterPoint(TargetChar);

	// 8 方向计算
	FVector2D MoveInput2D = FVector2D::ZeroVector;
	bool bHasInput = false;
	bool bSprinting = false;
	bool bTurningInPlace = false;

	if (PlayerChar)
	{
		MoveInput2D = PlayerChar->MovementVector;
		bHasInput = PlayerChar->GetHasMoveInput();
		bSprinting = PlayerChar->GetIsSprinting();
		bTurningInPlace = PlayerChar->GetIsTurningInPlace();
	}

	const ECustomDirection DirEnum = UCGameFunctionLibrary::GetDirectionFromInput2D(MoveInput2D);
	const FName DirName = UCGameFunctionLibrary::GetDirectionName(DirEnum);
	const float ForwardAngle = UCGameFunctionLibrary::GetForwardDirection(TargetChar);

	// 屏幕信息输出
	if (bDrawOnScreen)
	{
		AddFormattedScreenMessage(TEXT("--- [1. Movement & Input] ---"), FColor::Green);
		AddFormattedScreenMessage(FString::Printf(TEXT("  Speed2D: %.1f | Velocity.Z: %.1f | MaxSpeed: %.1f"), Speed2D, SpeedZ, CMC ? CMC->MaxWalkSpeed : 0.0f), FColor::White);
		AddFormattedScreenMessage(FString::Printf(TEXT("  Input2D: (%s) | HasInput: %s | Sprint: %s | TurnInPlace: %s"), *MoveInput2D.ToString(), bHasInput ? TEXT("YES") : TEXT("NO"), bSprinting ? TEXT("YES") : TEXT("NO"), bTurningInPlace ? TEXT("YES") : TEXT("NO")), FColor::White);
		AddFormattedScreenMessage(FString::Printf(TEXT("  8-Direction: %s | Forward Angle: %.1f deg"), *DirName.ToString(), ForwardAngle), FColor::Yellow);
		AddFormattedScreenMessage(FString::Printf(TEXT("  Movement Mode: %s"), CMC ? *CMC->GetMovementName() : TEXT("None")), FColor::White);
	}

	// 3D 空间绘制
	if (bDraw3DWorld && GetWorld())
	{
		// 朝向箭头 (绿色)
		DrawDebugDirectionArrow(CenterLoc, TargetChar->GetActorForwardVector(), 120.0f, FColor::Green, TEXT("Facing"));

		// 速度方向箭头 (黄色)
		if (Speed2D > 10.0f)
		{
			DrawDebugDirectionArrow(CenterLoc + FVector(0, 0, 10), Velocity.GetSafeNormal2D(), FMath::Clamp(Speed2D * 0.25f, 50.0f, 200.0f), FColor::Yellow, FString::Printf(TEXT("Vel: %.0f"), Speed2D));
		}

		// 加速度/输入方向箭头 (青色)
		if (CMC && !CMC->GetCurrentAcceleration().IsNearlyZero())
		{
			DrawDebugDirectionArrow(CenterLoc + FVector(0, 0, 20), CMC->GetCurrentAcceleration().GetSafeNormal2D(), 100.0f, FColor::Cyan, TEXT("Accel"));
		}
	}
}

// -------------------------------------------------------------
// 2. 目标锁定系统调试实现 (Lock-On Debug)
// -------------------------------------------------------------
void ACDebugActor::DrawLockOnDebug(AActor* Target, float DeltaTime)
{
	UCLockedTargetComponent* LockedComp = Target->FindComponentByClass<UCLockedTargetComponent>();
	if (!LockedComp) return;

	const bool bIsLocked = LockedComp->GetLocked();
	AActor* LockedTargetActor = LockedComp->GetCurLockedTarget();
	const FVector PlayerLoc = Target->GetActorLocation();

	// 获取角色脚底地面坐标
	FVector PlayerGroundLoc = PlayerLoc;
	if (const ACharacter* Char = Cast<ACharacter>(Target))
	{
		if (const UCapsuleComponent* Capsule = Char->GetCapsuleComponent())
		{
			PlayerGroundLoc.Z -= Capsule->GetScaledCapsuleHalfHeight();
		}
	}

	const float SearchRadius = LockedComp->GetLockedSearchRadius();

	// 获取当前摄像机视野内的所有候选目标
	TArray<FTargetCandidate> Candidates = UCGameFunctionLibrary::GetValidTargetCandidates(Target, SearchRadius);

	// 屏幕信息输出
	if (bDrawOnScreen)
	{
		AddFormattedScreenMessage(TEXT("--- [2. Target Lock-On System] ---"), FColor::Orange);
		AddFormattedScreenMessage(FString::Printf(TEXT("  Locked State: %s | Search Radius: %.0f | Candidates In View: %d"),
			bIsLocked ? TEXT("LOCKED") : TEXT("UNLOCKED"), SearchRadius, Candidates.Num()), bIsLocked ? FColor::Red : FColor::Silver);

		if (bIsLocked && IsValid(LockedTargetActor))
		{
			const float Distance = FVector::Dist(PlayerLoc, LockedTargetActor->GetActorLocation());
			AddFormattedScreenMessage(FString::Printf(TEXT("  Locked Target: %s (Distance: %.1f)"), *LockedTargetActor->GetName(), Distance), FColor::Yellow);
		}
		else
		{
			AddFormattedScreenMessage(TEXT("  Locked Target: None"), FColor::Silver);
		}
	}

	if (bDraw3DWorld && GetWorld())
	{
		// 1. 绘制锁定检测范围地面大圆 (Lock-On Search Circle)
		if (bDrawLockOnSearchRadius)
		{
			DrawDebugGroundCircle(PlayerGroundLoc, SearchRadius, LockOnSearchCircleColor, 64);
			DrawDebugString(GetWorld(), PlayerGroundLoc + FVector(SearchRadius, 0.0f, 15.0f),
				FString::Printf(TEXT("Lock-On Search Radius: %.0f"), SearchRadius), nullptr, LockOnSearchCircleColor, 0.0f, true, 1.0f);
		}

		// 2. 遍历并绘制视野内候选敌人 (Candidate Targets)
		if (bDrawLockOnCandidates)
		{
			for (const FTargetCandidate& Candidate : Candidates)
			{
				if (!Candidate.Actor || (bIsLocked && Candidate.Actor == LockedTargetActor))
				{
					continue; // 当前锁定的目标单独高亮绘制
				}

				const FVector CandLoc = Candidate.Actor->GetActorLocation();
				FVector CandGroundLoc = CandLoc;
				if (const ACharacter* CandChar = Cast<ACharacter>(Candidate.Actor))
				{
					if (const UCapsuleComponent* Capsule = CandChar->GetCapsuleComponent())
					{
						CandGroundLoc.Z -= Capsule->GetScaledCapsuleHalfHeight();
					}
				}
				const FVector CandHeadLoc = CandLoc + FVector(0.0f, 0.0f, 85.0f);
				const float CandDist = FVector::Dist(PlayerLoc, CandLoc);

				// 候选目标脚下绘制黄色小地圈 (半径 45)
				DrawDebugGroundCircle(CandGroundLoc, 45.0f, LockOnCandidateColor, 24);

				// 绘制玩家到候选目标的淡黄色视线
				DrawDebugLine(GetWorld(), PlayerLoc + FVector(0, 0, 45.0f), CandHeadLoc, FColor(255, 255, 0, 100), false, -1.0f, 0, 1.0f);

				// 候选目标头顶文字
				DrawDebugString(GetWorld(), CandHeadLoc + FVector(0, 0, 20.0f),
					FString::Printf(TEXT("[Candidate] %s\nDist: %.0f"), *Candidate.Actor->GetName(), CandDist),
					nullptr, LockOnCandidateColor, 0.0f, true, 1.0f);
			}
		}

		// 3. 绘制当前锁定目标 (Active Locked Target)
		if (bIsLocked && IsValid(LockedTargetActor))
		{
			const FVector TargetLoc = LockedTargetActor->GetActorLocation();
			FVector TargetGroundLoc = TargetLoc;
			if (const ACharacter* LockedChar = Cast<ACharacter>(LockedTargetActor))
			{
				if (const UCapsuleComponent* Capsule = LockedChar->GetCapsuleComponent())
				{
					TargetGroundLoc.Z -= Capsule->GetScaledCapsuleHalfHeight();
				}
			}
			const FVector TargetHeadLoc = TargetLoc + FVector(0.0f, 0.0f, 90.0f);
			const float Distance = FVector::Dist(PlayerLoc, TargetLoc);

			// 锁定目标脚下绘制红色粗线地圈 (半径 75)
			DrawDebugGroundCircle(TargetGroundLoc, 75.0f, LockOnTargetColor, 32);

			// 玩家到锁定目标的加粗锁定红色连线
			DrawDebugLine(GetWorld(), PlayerLoc + FVector(0, 0, 50.0f), TargetHeadLoc, LockOnTargetColor, false, -1.0f, 0, DebugLineThickness + 1.5f);

			// 锁定目标头顶红球与详细状态面板
			DrawDebugSphere(GetWorld(), TargetHeadLoc, 22.0f, 16, LockOnTargetColor, false, -1.0f, 0, DebugLineThickness);
			DrawDebugString(GetWorld(), TargetHeadLoc + FVector(0, 0, 35.0f),
				FString::Printf(TEXT(">>> [LOCKED TARGET] <<<\n%s (Dist: %.0f)"), *LockedTargetActor->GetName(), Distance),
				nullptr, LockOnTargetColor, 0.0f, true, 1.3f);
		}
	}
}

// -------------------------------------------------------------
// 3. GAS 属性与标签调试实现
// -------------------------------------------------------------
void ACDebugActor::DrawGASDebug(AActor* Target, float DeltaTime)
{
	UAbilitySystemComponent* ASC = GetTargetASC();
	if (!ASC) return;

	if (bDrawOnScreen)
	{
		AddFormattedScreenMessage(TEXT("--- [3. GAS Attributes & Tags] ---"), FColor::Emerald);

		// 基础属性 (Health, MaxHealth, Defense)
		bool bFoundHealth = false;
		float Health = ASC->GetGameplayAttributeValue(UCBaseAttributeSet::GetHealthAttribute(), bFoundHealth);
		bool bFoundMaxHealth = false;
		float MaxHealth = ASC->GetGameplayAttributeValue(UCBaseAttributeSet::GetMaxHealthAttribute(), bFoundMaxHealth);
		bool bFoundDefense = false;
		float Defense = ASC->GetGameplayAttributeValue(UCBaseAttributeSet::GetDefenseAttribute(), bFoundDefense);

		if (bFoundHealth && bFoundMaxHealth)
		{
			const float HealthPercent = MaxHealth > 0.0f ? (Health / MaxHealth) * 100.0f : 0.0f;
			AddFormattedScreenMessage(FString::Printf(TEXT("  Health: %.1f / %.1f (%.1f%%) | Defense: %.1f"), Health, MaxHealth, HealthPercent, Defense), FColor::Green);
		}

		// 玩家专属属性 (Stamina, ChargeEnergy)
		bool bFoundStamina = false;
		float Stamina = ASC->GetGameplayAttributeValue(UCPlayerAttributeSet::GetStaminaAttribute(), bFoundStamina);
		bool bFoundMaxStamina = false;
		float MaxStamina = ASC->GetGameplayAttributeValue(UCPlayerAttributeSet::GetMaxStaminaAttribute(), bFoundMaxStamina);

		if (bFoundStamina && bFoundMaxStamina)
		{
			AddFormattedScreenMessage(FString::Printf(TEXT("  Stamina: %.1f / %.1f"), Stamina, MaxStamina), FColor::Cyan);
		}

		bool bFoundCharge = false;
		float Charge = ASC->GetGameplayAttributeValue(UCPlayerAttributeSet::GetChargeEnergyAttribute(), bFoundCharge);
		bool bFoundMaxCharge = false;
		float MaxCharge = ASC->GetGameplayAttributeValue(UCPlayerAttributeSet::GetMaxChargeEnergyAttribute(), bFoundMaxCharge);
		bool bFoundChargeRate = false;
		float ChargeRate = ASC->GetGameplayAttributeValue(UCPlayerAttributeSet::GetChargeEnergyGainRateAttribute(), bFoundChargeRate);

		if (bFoundCharge && bFoundMaxCharge)
		{
			AddFormattedScreenMessage(FString::Printf(TEXT("  ChargeEnergy: %.1f / %.1f (+%.1f/s)"), Charge, MaxCharge, ChargeRate), FColor::Magenta);
		}

		// 拥有的 GameplayTags
		FGameplayTagContainer OwnedTags;
		ASC->GetOwnedGameplayTags(OwnedTags);
		if (OwnedTags.Num() > 0)
		{
			FString TagString;
			for (const FGameplayTag& Tag : OwnedTags)
			{
				TagString += Tag.ToString() + TEXT(", ");
			}
			TagString.RemoveFromEnd(TEXT(", "));
			AddFormattedScreenMessage(FString::Printf(TEXT("  Tags [%d]: %s"), OwnedTags.Num(), *TagString), FColor::Yellow);
		}
		else
		{
			AddFormattedScreenMessage(TEXT("  Tags: None"), FColor::Silver);
		}
	}
}

// -------------------------------------------------------------
// 4. 战斗与连段系统调试实现
// -------------------------------------------------------------
void ACDebugActor::DrawCombatDebug(AActor* Target, float DeltaTime)
{
	UCCombatComponent* CombatComp = Target->FindComponentByClass<UCCombatComponent>();
	if (!CombatComp) return;

	const int32 Mode = CombatComp->GetCurAtkMode();
	const int32 WaveIndex = CombatComp->GetWaveComboIndex();
	const bool bInWaveWindow = CombatComp->IsInWaveComboWindow();
	const bool bBufferedWave = CombatComp->HasBufferedWaveAttack();
	const bool bCanPreInput = CombatComp->GetCanPreInput();
	const FGameplayTag PreInputTag = CombatComp->GetPreInputTag();
	const FWeaponTraceState& TraceState = CombatComp->GetWeaponTraceState();

	if (bDrawOnScreen)
	{
		AddFormattedScreenMessage(TEXT("--- [4. Combat & Combo System] ---"), FColor::Red);
		AddFormattedScreenMessage(FString::Printf(TEXT("  Attack Mode: %d"), Mode), FColor::Yellow);
		AddFormattedScreenMessage(FString::Printf(TEXT("  Wave Combo: Step %d/4 | InWindow: %s | Buffered: %s"), WaveIndex, bInWaveWindow ? TEXT("YES (Can Combo)") : TEXT("NO"), bBufferedWave ? TEXT("YES") : TEXT("NO")), bInWaveWindow ? FColor::Green : FColor::White);
		AddFormattedScreenMessage(FString::Printf(TEXT("  PreInput: CanAccept=%s | BufferedTag=%s"), bCanPreInput ? TEXT("YES") : TEXT("NO"), PreInputTag.IsValid() ? *PreInputTag.ToString() : TEXT("None")), bCanPreInput ? FColor::Cyan : FColor::Silver);
		AddFormattedScreenMessage(FString::Printf(TEXT("  Weapon Trace: Samples=%d | HitActors=%d"), TraceState.LastFrameSamplePoints.Num(), TraceState.HitActors.Num()), FColor::White);
	}
}

// -------------------------------------------------------------
// 5. 动作对齐与吸附锁定调试实现 (Motion Warping & Combat Adsorption)
// -------------------------------------------------------------
void ACDebugActor::DrawMotionWarpingDebug(AActor* Target, float DeltaTime)
{
	ACharacter* TargetChar = Cast<ACharacter>(Target);
	if (!TargetChar) return;

	const FVector PlayerLoc = TargetChar->GetActorLocation();
	FVector PlayerGroundLoc = PlayerLoc;
	if (const UCapsuleComponent* Capsule = TargetChar->GetCapsuleComponent())
	{
		PlayerGroundLoc.Z -= Capsule->GetScaledCapsuleHalfHeight();
	}

	const FVector InputDir = UCGameFunctionLibrary::GetForwardDirectionVector(TargetChar);

	UCLockedTargetComponent* LockComp = Target->FindComponentByClass<UCLockedTargetComponent>();
	const bool bIsLocked = LockComp ? LockComp->GetLocked() : false;
	AActor* LockedTargetActor = LockComp ? LockComp->GetCurLockedTarget() : nullptr;

	// 吸附参数数据源：优先读「当前激活的攻击 GA」的真实配置，读不到才回退本 Actor 自存字段
	const UCGameFunctionLibrary::FCombatWarpParams WarpParams =
		bUseRuntimeWarpParams ? UCGameFunctionLibrary::ResolveCombatWarpParams(Target)
		                      : UCGameFunctionLibrary::FCombatWarpParams();

	const bool bFromRuntime = WarpParams.bResolvedFromAbility;
	const float MaxWarpDist = bFromRuntime ? WarpParams.MaxWarpDistance : MotionWarpingMaxDistance;
	const float OffsetDist = bFromRuntime ? WarpParams.TargetOffsetDistance : MotionWarpingTargetOffset;
	const float SearchRadius = MotionWarpingSearchRadius;

	// 运行时没有 AttackRange 判据（HandleLockedWarpTarget 只比较 MaxWarpDistance），
	// 该值仅作为兜底参考圈保留，不再参与落点分区判定
	const float AttackRange = MotionWarpingAttackRange;

	// 1. 锁定状态 (与 HandleLockedWarpTarget 同判据: Dist2D <= MaxWarpDistance ? (Dist2D <= OffsetDist ? 原地对齐 : 吸附身前) : 移除 WarpTarget)
	if (bIsLocked && IsValid(LockedTargetActor))
	{
		const FVector EnemyLoc = LockedTargetActor->GetActorLocation();
		FVector EnemyGroundLoc = EnemyLoc;
		if (const ACharacter* EnemyChar = Cast<ACharacter>(LockedTargetActor))
		{
			if (const UCapsuleComponent* Capsule = EnemyChar->GetCapsuleComponent())
			{
				EnemyGroundLoc.Z -= Capsule->GetScaledCapsuleHalfHeight();
			}
		}

		const float Dist2D = FVector::Dist2D(PlayerLoc, EnemyLoc);
		const FVector DirToEnemy = (EnemyLoc - PlayerLoc).GetSafeNormal2D();
		const FVector DirToChar = (PlayerLoc - EnemyLoc).GetSafeNormal2D();

		// 未出招时圈仍按配置画（站立调参预览），但明确标注"此刻没有 warp target 写入"
		const bool bMoveActive = bFromRuntime && WarpParams.bFromActiveAbility;

		FVector WarpDestLoc = PlayerLoc;
		FString ZoneDescription;
		FColor ZoneColor = FColor::White;

		if (!bFromRuntime)
		{
			ZoneDescription = TEXT("FALLBACK SOURCE (DebugActor fields, no attack GA found)");
			ZoneColor = FColor::Silver;
			WarpDestLoc = PlayerLoc;
		}
		else if (!WarpParams.bWarpingEnabled)
		{
			// 该招关了吸附 → 此刻根本不会写入 warp target
			WarpDestLoc = PlayerLoc;
			ZoneDescription = TEXT("THIS MOVE HAS MOTION WARPING DISABLED (No Warp Target Written)");
			ZoneColor = FColor::Silver;
		}
		// 判定 1: 在最大吸附圈内
		else if (Dist2D <= MaxWarpDist)
		{
			if (Dist2D <= OffsetDist)
			{
				// 已贴脸：原地保持不倒拽，仅对齐朝向
				WarpDestLoc = PlayerLoc;
				ZoneDescription = TEXT("TOO CLOSE (Hold Position & Face Enemy, No Backward Drag)");
				ZoneColor = FColor::Cyan;
			}
			else
			{
				WarpDestLoc = EnemyLoc + DirToChar * OffsetDist;
				WarpDestLoc.Z = PlayerLoc.Z;
				ZoneDescription = TEXT("SNAP TO ENEMY (Snap to Offset Distance)");
				ZoneColor = FColor::Yellow;
			}
		}
		// 判定 2: 超出最大吸附圈 → 移除 WarpTarget，保持动画原生 Root Motion（转向由 ANS_RotateCharacter 接管）
		else
		{
			WarpDestLoc = PlayerLoc;
			ZoneDescription = TEXT("OUT OF RANGE (No Warp Target -> Native Root Motion + Rotate)");
			ZoneColor = FColor::Silver;
		}

		if (!bMoveActive && bFromRuntime && WarpParams.bWarpingEnabled)
		{
			ZoneDescription += TEXT("  [config preview - no ability currently active]");
		}

		if (bDrawOnScreen)
		{
			AddFormattedScreenMessage(TEXT("--- [5. Motion Warping & Combat Adsorption (LOCKED)] ---"), FColor::Turquoise);
			AddFormattedScreenMessage(FString::Printf(TEXT("  Source: %s | Target: %s | Dist2D: %.1f"),
				bFromRuntime
					? *(WarpParams.SourceName + (WarpParams.bFromActiveAbility ? TEXT(" (ACTIVE)") : TEXT(" (learned, idle preview)")))
					: TEXT("Fallback (DebugActor fields - no attack GA on ASC)"),
				*LockedTargetActor->GetName(), Dist2D), FColor::White);
			AddFormattedScreenMessage(FString::Printf(TEXT("  MaxWarpDist: %.0f | Offset: %.0f | WarpTarget: %s"),
				MaxWarpDist, OffsetDist,
				*(bFromRuntime ? WarpParams.WarpTargetName.ToString() : FString(TEXT("N/A")))), FColor::White);
			AddFormattedScreenMessage(FString::Printf(TEXT("  Reference Only (no runtime gate): AttackRange: %.0f | SearchRadius: %.0f"),
				AttackRange, SearchRadius), FColor::Silver);
			AddFormattedScreenMessage(FString::Printf(TEXT("  Status: %s"), *ZoneDescription), ZoneColor);
		}

		if (bDraw3DWorld && GetWorld())
		{
			if (bDrawMotionWarpingRadius)
			{
				// 兜底参考圈：AttackRange（运行时没有这个判据，仅在没有真实数据可显时画出来当参照）
				if (!bFromRuntime)
				{
					DrawDebugGroundCircle(PlayerGroundLoc, AttackRange, AttackRangeCircleColor, 48);
					DrawDebugString(GetWorld(), PlayerGroundLoc + FVector(AttackRange, 0.0f, 15.0f),
						FString::Printf(TEXT("Attack Range (Fallback, No Runtime Gate): %.0f"), AttackRange), nullptr, AttackRangeCircleColor, 0.0f, true, 1.0f);
				}

				// 真实最大吸附圈（读自当前激活攻击 GA 的 MaxWarpDistance）
				DrawDebugGroundCircle(PlayerGroundLoc, MaxWarpDist, MotionWarpingCircleColor, 64);
				DrawDebugString(GetWorld(), PlayerGroundLoc + FVector(MaxWarpDist, 0.0f, 10.0f),
					FString::Printf(TEXT("Max Warp Distance (%s): %.0f"),
						bFromRuntime ? *WarpParams.SourceName : TEXT("fallback"), MaxWarpDist),
					nullptr, MotionWarpingCircleColor, 0.0f, true, 1.0f);

				// 在敌人脚下绘制身前停顿偏移圆圈
				DrawDebugGroundCircle(EnemyGroundLoc, OffsetDist, FColor(255, 200, 0, 180), 32);
			}

			if (bDrawWarpDestination)
			{
				// 在理想落点绘制标记球体
				DrawDebugSphere(GetWorld(), WarpDestLoc + FVector(0, 0, 15.0f), 18.0f, 12, ZoneColor, false, -1.0f, 0, DebugLineThickness + 1.0f);

				// 绘制从玩家到目标落点的突进轨迹
				if (FVector::Dist2D(PlayerLoc, WarpDestLoc) > 10.0f)
				{
					DrawDebugDirectionArrow(PlayerLoc + FVector(0, 0, 20.0f), (WarpDestLoc - PlayerLoc).GetSafeNormal2D(),
						FVector::Dist2D(PlayerLoc, WarpDestLoc), ZoneColor, TEXT("Warp Vector"));
				}

				// 绘制吸附对齐朝向箭头（朝向敌人）
				DrawDebugDirectionArrow(WarpDestLoc + FVector(0, 0, 15.0f), DirToEnemy,
					70.0f, FColor::Green, TEXT("Warp Face"));

				// 标注理想落点文字
				DrawDebugString(GetWorld(), WarpDestLoc + FVector(0, 0, 40.0f),
					FString::Printf(TEXT("[Warp Destination: %s]"), *ZoneDescription), nullptr, ZoneColor, 0.0f, true, 1.1f);
			}
		}
	}
	// 2. 未锁定状态 (SearchRadius & Closest Enemy / Free Input)
	else
	{
		AActor* ClosestEnemy = nullptr;
		float ClosestDistSq = FMath::Square(SearchRadius);

		TArray<FOverlapResult> Overlaps;
		FCollisionQueryParams QueryParams;
		QueryParams.AddIgnoredActor(TargetChar);

		FCollisionShape Sphere = FCollisionShape::MakeSphere(SearchRadius);
		if (TargetChar->GetWorld()->OverlapMultiByChannel(
			Overlaps,
			PlayerLoc,
			FQuat::Identity,
			ECC_Enemy,
			Sphere,
			QueryParams))
		{
			for (const FOverlapResult& Overlap : Overlaps)
			{
				AActor* Candidate = Overlap.GetActor();
				if (!Candidate || !Candidate->ActorHasTag(EnemyTag)) continue;

				const float DistSq = FVector::DistSquared2D(PlayerLoc, Candidate->GetActorLocation());
				if (DistSq < ClosestDistSq)
				{
					ClosestDistSq = DistSq;
					ClosestEnemy = Candidate;
				}
			}
		}

		if (bDraw3DWorld && bDrawMotionWarpingRadius && GetWorld())
		{
			// 紫色圈仅为「本调试器找最近敌人」的搜索范围，运行时未锁定并不自动索敌
			DrawDebugGroundCircle(PlayerGroundLoc, SearchRadius, SearchRadiusCircleColor, 48);
			DrawDebugString(GetWorld(), PlayerGroundLoc + FVector(SearchRadius, 0.0f, 10.0f),
				FString::Printf(TEXT("Debug Search Radius (NOT a runtime warp gate): %.0f"), SearchRadius), nullptr, SearchRadiusCircleColor, 0.0f, true, 1.0f);

			// 真实吸附圈：未锁定时运行时走 RemoveWarpTarget（无吸附），此处按当前攻击 GA 配置画出"若锁定则突进到这里"
			if (bFromRuntime)
			{
				DrawDebugGroundCircle(PlayerGroundLoc, MaxWarpDist, MotionWarpingCircleColor, 64);
				DrawDebugString(GetWorld(), PlayerGroundLoc + FVector(MaxWarpDist, 0.0f, 25.0f),
					FString::Printf(TEXT("Max Warp If Locked (%s): %.0f"), *WarpParams.SourceName, MaxWarpDist),
					nullptr, MotionWarpingCircleColor, 0.0f, true, 1.0f);
			}
		}

		if (ClosestEnemy)
		{
			const FVector EnemyLoc = ClosestEnemy->GetActorLocation();
			FVector EnemyGroundLoc = EnemyLoc;
			if (const ACharacter* EnemyChar = Cast<ACharacter>(ClosestEnemy))
			{
				if (const UCapsuleComponent* Capsule = EnemyChar->GetCapsuleComponent())
				{
					EnemyGroundLoc.Z -= Capsule->GetScaledCapsuleHalfHeight();
				}
			}

			const float Dist2D = FMath::Sqrt(ClosestDistSq);
			const FVector DirToEnemy = (EnemyLoc - PlayerLoc).GetSafeNormal2D();
			const FVector DirToChar = (PlayerLoc - EnemyLoc).GetSafeNormal2D();

			FVector WarpDestLoc = PlayerLoc;
			if (Dist2D <= OffsetDist)
			{
				WarpDestLoc = PlayerLoc;
			}
			else
			{
				WarpDestLoc = EnemyLoc + DirToChar * OffsetDist;
				WarpDestLoc.Z = PlayerLoc.Z;
			}

			if (bDrawOnScreen)
			{
				AddFormattedScreenMessage(TEXT("--- [5. Motion Warping & Combat Adsorption (UNLOCKED)] ---"), FColor::Turquoise);
				AddFormattedScreenMessage(FString::Printf(TEXT("  Closest Enemy (debug search only): %s | Dist2D: %.1f / Radius: %.1f"), *ClosestEnemy->GetName(), Dist2D, SearchRadius), FColor::Green);
				AddFormattedScreenMessage(TEXT("  ACTUAL RUNTIME: No Lock -> CombatTarget Removed, Pure Root Motion (NO auto-snap)"), FColor::Silver);
				AddFormattedScreenMessage(TEXT("  Below markers = HYPOTHETICAL destination IF this target were locked"), FColor::Yellow);
			}

			if (bDraw3DWorld && GetWorld())
			{
				// 在最近敌人脚下绘制身前停顿偏移圆圈
				DrawDebugGroundCircle(EnemyGroundLoc, OffsetDist, FColor(255, 200, 0, 180), 32);

				if (bDrawWarpDestination)
				{
					// 在理想落点绘制标记球体
					DrawDebugSphere(GetWorld(), WarpDestLoc + FVector(0, 0, 15.0f), 18.0f, 12, SearchRadiusCircleColor, false, -1.0f, 0, DebugLineThickness + 1.0f);

					// 绘制突进连线与箭头
					if (FVector::Dist2D(PlayerLoc, WarpDestLoc) > 10.0f)
					{
						DrawDebugDirectionArrow(PlayerLoc + FVector(0, 0, 20.0f), (WarpDestLoc - PlayerLoc).GetSafeNormal2D(),
							FVector::Dist2D(PlayerLoc, WarpDestLoc), SearchRadiusCircleColor, TEXT("Hypothetical Warp Vector"));
					}

					// 绘制朝向箭头
					DrawDebugDirectionArrow(WarpDestLoc + FVector(0, 0, 15.0f), DirToEnemy,
						70.0f, FColor::Green, TEXT("Hypothetical Face"));

					DrawDebugString(GetWorld(), WarpDestLoc + FVector(0, 0, 40.0f),
						TEXT("[Warp Destination IF Locked]"), nullptr, SearchRadiusCircleColor, 0.0f, true, 1.1f);
				}
			}
		}
		else
		{
			// 无敌人 -> 按照玩家输入方向或当前朝向
			const FVector FinalInputDir = !InputDir.IsNearlyZero() ? InputDir : TargetChar->GetActorForwardVector().GetSafeNormal2D();

			if (bDrawOnScreen)
			{
				AddFormattedScreenMessage(TEXT("--- [5. Motion Warping & Combat Adsorption (UNLOCKED)] ---"), FColor::Turquoise);
				AddFormattedScreenMessage(FString::Printf(TEXT("  Status: NO ENEMY IN SEARCH RADIUS (Free Attack by Input/Forward) | Radius: %.0f"), SearchRadius), FColor::Silver);
			}

			if (bDraw3DWorld && GetWorld())
			{
				DrawDebugDirectionArrow(PlayerGroundLoc + FVector(0, 0, 20.0f), FinalInputDir,
					FMath::Min(SearchRadius, 180.0f), SearchRadiusCircleColor, TEXT("Attack Input Dir"));
			}
		}
	}

	// 3. 绘制正在生效的 Motion Warping Targets (底层组件中的实际目标)
	if (bDrawActiveWarpTargets && bDraw3DWorld && GetWorld())
	{
		if (UMotionWarpingComponent* WarpingComp = Target->FindComponentByClass<UMotionWarpingComponent>())
		{
			TConstArrayView<FMotionWarpingTarget> Targets = WarpingComp->GetWarpTargets();
			for (const FMotionWarpingTarget& WarpTarget : Targets)
			{
				const FVector Loc = WarpTarget.Location;
				const FRotator Rot = WarpTarget.Rotation;

				DrawDebugSphere(GetWorld(), Loc, 14.0f, 10, FColor::Turquoise, false, -1.0f, 0, DebugLineThickness);
				DrawDebugDirectionArrow(Loc, Rot.Vector(), 50.0f, FColor::Turquoise, WarpTarget.Name.ToString());
			}
		}
	}
}

// -------------------------------------------------------------
// 6. 武器攻击轨迹扫掠调试实现 (Attack Trace Debug)
// -------------------------------------------------------------
void ACDebugActor::DrawAttackTraceDebug(AActor* Target, float DeltaTime)
{
	UCCombatComponent* CombatComp = Target->FindComponentByClass<UCCombatComponent>();
	if (!CombatComp) return;

	const FWeaponTraceState& TraceState = CombatComp->GetWeaponTraceState();
	const bool bIsTracing = (TraceState.LastFrameSamplePoints.Num() > 0);

	if (bDrawOnScreen)
	{
		AddFormattedScreenMessage(TEXT("--- [6. Weapon Attack Trace] ---"), FColor::Yellow);
		AddFormattedScreenMessage(FString::Printf(TEXT("  Active Trace Window: %s | Active Samples: %d | Hit Actors This Swing: %d"),
			bIsTracing ? TEXT("ACTIVE (Sweeping)") : TEXT("IDLE"),
			TraceState.LastFrameSamplePoints.Num(),
			TraceState.HitActors.Num()),
			bIsTracing ? FColor::Green : FColor::Silver);

		if (TraceState.HitActors.Num() > 0)
		{
			FString HitNames;
			for (const TWeakObjectPtr<AActor>& HitActor : TraceState.HitActors)
			{
				if (HitActor.IsValid())
				{
					HitNames += HitActor->GetName() + TEXT(", ");
				}
			}
			HitNames.RemoveFromEnd(TEXT(", "));
			AddFormattedScreenMessage(FString::Printf(TEXT("  Hit Targets: %s"), *HitNames), FColor::Red);
		}
	}

	if (bDraw3DWorld && bDrawLiveSamplePoints && bIsTracing && GetWorld())
	{
		// 在当前活动的采样点处绘制小球体与连接骨干线
		const TArray<FVector>& Points = TraceState.LastFrameSamplePoints;
		for (int32 i = 0; i < Points.Num(); ++i)
		{
			const FColor PointColor = (i == Points.Num() - 1) ? AttackTraceTipColor : AttackTraceLineColor;
			DrawDebugSphere(GetWorld(), Points[i], 6.0f, 8, PointColor, false, -1.0f, 0, 1.5f);

			if (i > 0)
			{
				DrawDebugLine(GetWorld(), Points[i - 1], Points[i], AttackTraceLineColor, false, -1.0f, 0, DebugLineThickness);
			}
		}
	}
}

// -------------------------------------------------------------
// 7. 剑气与弹道调试实现
// -------------------------------------------------------------
void ACDebugActor::DrawSwordWaveDebug(AActor* Target, float DeltaTime)
{
	if (!GetWorld()) return;

	TArray<AActor*> SwordWaveActors;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ACSwrdWaveActor::StaticClass(), SwordWaveActors);

	if (bDrawOnScreen)
	{
		AddFormattedScreenMessage(TEXT("--- [7. Sword Wave & Projectiles] ---"), FColor::Cyan);
		AddFormattedScreenMessage(FString::Printf(TEXT("  Active Sword Waves: %d"), SwordWaveActors.Num()), SwordWaveActors.Num() > 0 ? FColor::Green : FColor::Silver);
	}

	for (int32 Index = 0; Index < SwordWaveActors.Num(); ++Index)
	{
		ACSwrdWaveActor* Wave = Cast<ACSwrdWaveActor>(SwordWaveActors[Index]);
		if (!Wave) continue;

		const FVector WaveLoc = Wave->GetActorLocation();
		const FVector Velocity = Wave->GetVelocity();
		const float Speed = Velocity.Size();

		if (bDrawOnScreen)
		{
			AddFormattedScreenMessage(FString::Printf(TEXT("    Wave [%d]: Speed=%.1f | Loc=(%.0f, %.0f, %.0f)"),
				Index, Speed, WaveLoc.X, WaveLoc.Y, WaveLoc.Z), FColor::Yellow);
		}

		if (bDraw3DWorld && bDrawSwordWaveFlight)
		{
			const FVector BoxExtent = Wave->GetCollisionBox() ? Wave->GetCollisionBox()->GetScaledBoxExtent() : SwordWaveDebugBoxExtent;
			const FQuat BoxQuat = Wave->GetActorQuat();

			// 绘制剑气 3D 碰撞盒
			DrawDebugBox(GetWorld(), WaveLoc, BoxExtent, BoxQuat, SwordWaveDebugBoxColor, false, -1.0f, 0, DebugLineThickness);

			// 绘制剑气前进朝向线
			DrawDebugDirectionArrow(WaveLoc, Wave->GetActorForwardVector(), BoxExtent.X + 80.0f, SwordWaveDebugBoxColor, FString::Printf(TEXT("Wave #%d"), Index));
		}
	}
}
