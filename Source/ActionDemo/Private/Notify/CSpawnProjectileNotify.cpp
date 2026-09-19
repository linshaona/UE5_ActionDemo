// make by linshao

#include "Notify/CSpawnProjectileNotify.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Gameobjects/CProjectile.h"
#include "GameplayTags/Tags.h"
#include "Damage/CDamageTypes.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"

UCSpawnProjectileNotify::UCSpawnProjectileNotify()
{
	EventTag = CTags::Event::Combat::SpawnProjectile;

#if WITH_EDITORONLY_DATA
	NotifyColor = FColor(0, 220, 255, 255); // 明亮青蓝色 (Cyan)
#endif
}

FString UCSpawnProjectileNotify::GetNotifyName_Implementation() const
{
	return TEXT("Spawn Projectile");
}

void UCSpawnProjectileNotify::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	if (!MeshComp) return;

	AActor* OwnerActor = MeshComp->GetOwner();
	if (!OwnerActor) return;

	// 1. 计算并预览生成点的 Transform (位置与朝向)
	FVector PreviewSpawnLocation;
	FRotator PreviewSpawnRotation = OwnerActor->GetActorRotation();
	bool bFoundSocket = false;

	if (!DirectSpawnSocketName.IsNone() && MeshComp->DoesSocketExist(DirectSpawnSocketName))
	{
		PreviewSpawnLocation = MeshComp->GetSocketLocation(DirectSpawnSocketName);
		PreviewSpawnRotation = MeshComp->GetSocketRotation(DirectSpawnSocketName);
		bFoundSocket = true;
	}

	if (!bFoundSocket)
	{
		const FVector Forward = OwnerActor->GetActorForwardVector();
		const FVector Right = OwnerActor->GetActorRightVector();
		const FVector Up = OwnerActor->GetActorUpVector();
		PreviewSpawnLocation = OwnerActor->GetActorLocation()
			+ Forward * DirectSpawnOffset.X
			+ Right * DirectSpawnOffset.Y
			+ Up * DirectSpawnOffset.Z;
	}

	// 2. 调试可视化：绘制投射物生成的球形线框与朝向箭头
	if (bDrawDebug && MeshComp->GetWorld())
	{
		UWorld* World = MeshComp->GetWorld();

		DrawDebugSphere(
			World,
			PreviewSpawnLocation,
			DebugSphereRadius,
			12,
			DebugSphereColor,
			false,
			DebugDrawDuration,
			0,
			DebugLineThickness
		);

		const FVector ForwardDirection = PreviewSpawnRotation.Vector();
		DrawDebugDirectionalArrow(
			World,
			PreviewSpawnLocation,
			PreviewSpawnLocation + ForwardDirection * (DebugSphereRadius + 80.0f),
			15.0f,
			DebugSphereColor,
			false,
			DebugDrawDuration,
			0,
			DebugLineThickness
		);

		DrawDebugString(
			World,
			PreviewSpawnLocation + FVector(0.0f, 0.0f, DebugSphereRadius + 15.0f),
			FString::Printf(TEXT("Spawn Projectile (Socket: %s)"), *DirectSpawnSocketName.ToString()),
			nullptr,
			DebugSphereColor,
			DebugDrawDuration,
			true,
			1.1f
		);
	}

	bool bHandledByGAS = false;

	// 3. 通过角色的 ASC 发送 GameplayEvent，由当前运行的 UCEnemyRangedAttack GA 接收并处理生成
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor);
	if (ASC && EventTag.IsValid())
	{
		FGameplayEventData Payload;
		Payload.EventTag = EventTag;
		Payload.Instigator = OwnerActor;
		Payload.Target = OwnerActor;
		Payload.ContextHandle = ASC->MakeEffectContext();

		const int32 HandledCount = ASC->HandleGameplayEvent(EventTag, &Payload);
		bHandledByGAS = (HandledCount > 0);
	}

	// 4. 独立直出备用模式 (仅在权威端且未通过 GAS 处理时直接生成)
	if (bDirectSpawnIfNoGAS && !bHandledByGAS && DirectProjectileClass.Get() && OwnerActor->HasAuthority())
	{
		UWorld* World = OwnerActor->GetWorld();
		if (!World) return;

		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = OwnerActor;
		SpawnParams.Instigator = Cast<APawn>(OwnerActor);
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		if (ACProjectile* Projectile = World->SpawnActor<ACProjectile>(DirectProjectileClass, PreviewSpawnLocation, PreviewSpawnRotation, SpawnParams))
		{
			FCDamageEffectParams Params;
			Params.SourceActor = OwnerActor;
			Params.BaseDamage = DirectBaseDamage;
			Params.ChargeMultiplier = 1.0f;
			Projectile->InitializeProjectile(Params);
		}
	}
}
