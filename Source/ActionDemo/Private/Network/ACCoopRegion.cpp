// make by linshao

#include "Network/ACCoopRegion.h"

#include "Character/CBaseEnemyCharacter.h"
#include "Components/ArrowComponent.h"
#include "Components/DrawSphereComponent.h"
#include "Components/TextRenderComponent.h"
#include "DrawDebugHelpers.h"

ACCoopRegion::ACCoopRegion(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	BossSpawnPoint = ObjectInitializer.CreateEditorOnlyDefaultSubobject<USceneComponent>(this, TEXT("BossSpawnPoint"));
	if (BossSpawnPoint)
	{
		BossSpawnPoint->SetupAttachment(Root);
		BossSpawnPoint->SetRelativeLocation(FVector(600.0f, 0.0f, 0.0f));
		if (UArrowComponent* Arrow = ObjectInitializer.CreateEditorOnlyDefaultSubobject<UArrowComponent>(this, TEXT("BossSpawnArrow")))
		{
			Arrow->SetupAttachment(BossSpawnPoint);
			Arrow->ArrowSize = 1.5f;
		}
	}

	RevivePoint = ObjectInitializer.CreateEditorOnlyDefaultSubobject<USceneComponent>(this, TEXT("RevivePoint"));
	if (RevivePoint)
	{
		RevivePoint->SetupAttachment(Root);
		RevivePoint->SetRelativeLocation(FVector(-600.0f, 0.0f, 0.0f));
		if (UArrowComponent* Arrow = ObjectInitializer.CreateEditorOnlyDefaultSubobject<UArrowComponent>(this, TEXT("ReviveArrow")))
		{
			Arrow->SetupAttachment(RevivePoint);
			Arrow->ArrowSize = 1.5f;
		}
	}

	ArenaSphere = ObjectInitializer.CreateEditorOnlyDefaultSubobject<UDrawSphereComponent>(this, TEXT("ArenaSphere"));
	if (ArenaSphere)
	{
		ArenaSphere->SetupAttachment(Root);
		ArenaSphere->InitSphereRadius(ArenaRadius);
		ArenaSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ArenaSphere->bIsEditorOnly = true;
	}

	RegionLabel = ObjectInitializer.CreateEditorOnlyDefaultSubobject<UTextRenderComponent>(this, TEXT("RegionLabel"));
	if (RegionLabel)
	{
		RegionLabel->SetupAttachment(Root);
		RegionLabel->SetRelativeLocation(FVector(0.0f, 0.0f, 250.0f));
		RegionLabel->SetHorizontalAlignment(EHTA_Center);
		RegionLabel->bIsEditorOnly = true;
		RegionLabel->SetText(FText::FromString(FString::Printf(TEXT("Region %d"), RegionIndex)));
	}
}

FTransform ACCoopRegion::GetBossSpawnTransform() const
{
	return BossSpawnPoint ? BossSpawnPoint->GetComponentTransform() : GetActorTransform();
}

bool ACCoopRegion::ContainsEnemy(const ACBaseEnemyCharacter* Enemy) const
{
	if (!Enemy)
	{
		return false;
	}

	// 首选：敌人摆在 RegionLevel 子关卡里，流送加载后按关卡包名精确归属
	if (!RegionLevel.IsNull() && Enemy->GetLevel())
	{
		const FString EnemyLevelPackage = Enemy->GetLevel()->GetOutermost()->GetName();
		const FString RegionLevelPackage = RegionLevel.ToSoftObjectPath().GetLongPackageName();
		if (EnemyLevelPackage == RegionLevelPackage)
		{
			return true;
		}
	}

	// 次选：关卡作者手动打 Region_N 标签（适合子关卡与 persistent 混合摆放）
	const FName RegionTag(*FString::Printf(TEXT("Region_%d"), RegionIndex));
	if (Enemy->ActorHasTag(RegionTag))
	{
		return true;
	}

	// 兜底：persistent 关卡中的常见摆位（主生成点/附加生成点都在认领圈内）
	return FVector::Dist2D(Enemy->GetActorLocation(), GetArenaCenter()) <= EnemyClaimRadius;
}

TArray<FBossSpawnInfo> ACCoopRegion::GetResolvedBossSpawns() const
{
	// 条目 0 = 主 Boss（BossClassOverride 可空 → GM 回落 GameMode 默认类），其余为 ExtraBosses
	TArray<FBossSpawnInfo> Resolved;
	FBossSpawnInfo& Primary = Resolved.AddDefaulted_GetRef();
	Primary.BossClass = BossClassOverride;
	Primary.Spawn = GetBossSpawnTransform();

	// 附加 Boss：类空回落主类；偏移零向量沿主生成点朝向的横向交替排开（+右 -右…，间距 500，与复活槽位展开同一思路）
	const FTransform PrimarySpawn = Primary.Spawn;
	const FVector Side = PrimarySpawn.GetRotation().RotateVector(FVector::RightVector);
	constexpr float AutoSlotSpacing = 500.0f;
	int32 AutoSlotIndex = 0;
	for (const FExtraBossSpawn& Extra : ExtraBosses)
	{
		FBossSpawnInfo& Entry = Resolved.AddDefaulted_GetRef();
		Entry.BossClass = Extra.BossClass ? Extra.BossClass : BossClassOverride;
		if (Extra.SpawnOffset.IsNearlyZero())
		{
			const float Signed = (AutoSlotIndex % 2 == 0) ? 1.0f : -1.0f;
			const float Distance = AutoSlotSpacing * (AutoSlotIndex / 2 + 1);
			Entry.Spawn = FTransform(PrimarySpawn.GetRotation(), PrimarySpawn.GetLocation() + Side * Signed * Distance);
			++AutoSlotIndex;
		}
		else
		{
			Entry.Spawn = FTransform(PrimarySpawn.GetRotation(), GetActorLocation() + Extra.SpawnOffset);
		}
	}
	return Resolved;
}

FTransform ACCoopRegion::GetReviveTransform() const
{
	return RevivePoint ? RevivePoint->GetComponentTransform() : GetActorTransform();
}

void ACCoopRegion::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

#if ENABLE_DRAW_DEBUG
	if (!bDrawDebugInGame || !GetWorld() || !GetWorld()->IsPlayInEditor())
	{
		return;
	}

	const FVector Center = GetArenaCenter();
	const FVector Up(0.0f, 0.0f, 1.0f);
	DrawDebugCircle(GetWorld(), Center, ArenaRadius, 48, FColor::Green, false, 0.0f, 0, 1.5f, FVector(1.0f, 0.0f, 0.0f), FVector(0.0f, 1.0f, 0.0f), false);
	DrawDebugString(GetWorld(), Center + Up * 150.0f, FString::Printf(TEXT("Region %d ARENA"), RegionIndex), nullptr, FColor::Green, 0.0f, true);
	DrawDebugString(GetWorld(), GetBossSpawnTransform().GetLocation() + Up * 120.0f, TEXT("BOSS"), nullptr, FColor::Red, 0.0f, true);
	DrawDebugString(GetWorld(), GetReviveTransform().GetLocation() + Up * 120.0f, TEXT("REVIVE"), nullptr, FColor::Cyan, 0.0f, true);

	// Boss 编队附加生成点：与 GM 实际解析结果一致（类回落/自动排开后的落点）
	const TArray<FBossSpawnInfo> BossSpawns = GetResolvedBossSpawns();
	for (int32 Index = 1; Index < BossSpawns.Num(); ++Index)
	{
		const FVector Location = BossSpawns[Index].Spawn.GetLocation();
		DrawDebugSphere(GetWorld(), Location, 40.0f, 12, FColor::Red, false, 0.0f, 0, 1.5f);
		DrawDebugString(GetWorld(), Location + Up * 120.0f, FString::Printf(TEXT("BOSS %d"), Index + 1), nullptr, FColor::Red, 0.0f, true);
	}
#endif
}

#if WITH_EDITOR
void ACCoopRegion::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	if (ArenaSphere)
	{
		ArenaSphere->SetSphereRadius(ArenaRadius);
	}
	if (RegionLabel)
	{
		RegionLabel->SetText(FText::FromString(FString::Printf(TEXT("Region %d"), RegionIndex)));
	}
}
#endif
