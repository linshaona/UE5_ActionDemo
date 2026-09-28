// make by linshao

#include "Notify/CSpawnShockwaveNotify.h"

#include "Gameobjects/CShockwaveActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"

UCSpawnShockwaveNotify::UCSpawnShockwaveNotify()
{
	WaveClass = ACShockwaveActor::StaticClass();

#if WITH_EDITORONLY_DATA
	NotifyColor = FColor(255, 140, 0, 255); // 橙色 (Orange)
#endif
}

FString UCSpawnShockwaveNotify::GetNotifyName_Implementation() const
{
	return TEXT("Spawn Shockwave");
}

void UCSpawnShockwaveNotify::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	if (!MeshComp) return;

	AActor* OwnerActor = MeshComp->GetOwner();
	if (!OwnerActor || !WaveClass.Get()) return;

	// Notify 双端都会 fire，波实体为复制 Actor，仅在服务端生成一次
	if (!OwnerActor->HasAuthority()) return;

	UWorld* World = OwnerActor->GetWorld();
	if (!World) return;

	// 生成点：优先插槽，缺省角色位置 + 前/右/上偏移组合
	FVector SpawnLocation = OwnerActor->GetActorLocation();
	if (!SpawnSocketName.IsNone() && MeshComp->DoesSocketExist(SpawnSocketName))
	{
		SpawnLocation = MeshComp->GetSocketLocation(SpawnSocketName);
	}
	else
	{
		const FVector Forward = OwnerActor->GetActorForwardVector();
		const FVector Right = OwnerActor->GetActorRightVector();
		const FVector Up = OwnerActor->GetActorUpVector();
		SpawnLocation += Forward * SpawnOffset.X + Right * SpawnOffset.Y + Up * SpawnOffset.Z;
	}

	// 调试标记
	if (bDrawDebug)
	{
		DrawDebugSphere(World, SpawnLocation, DebugSphereRadius, 12, DebugColor, false, DebugDrawDuration, 0, 2.0f);
		DrawDebugString(World, SpawnLocation + FVector(0.0f, 0.0f, DebugSphereRadius + 15.0f),
			TEXT("Spawn Shockwave"), nullptr, DebugColor, DebugDrawDuration, true, 1.1f);
	}

	// 生成波实体：参数全部来自 WaveClass 资产默认值，波内 BeginPlay 自举（SourceActor = Instigator）
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = OwnerActor;
	SpawnParams.Instigator = Cast<APawn>(OwnerActor);
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	World->SpawnActor<ACShockwaveActor>(WaveClass, SpawnLocation, FRotator::ZeroRotator, SpawnParams);
}
