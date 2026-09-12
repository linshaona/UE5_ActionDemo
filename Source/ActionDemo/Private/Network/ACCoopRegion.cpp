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
