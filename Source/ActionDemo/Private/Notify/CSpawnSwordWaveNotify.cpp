// make by linshao

#include "Notify/CSpawnSwordWaveNotify.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Gameobjects/CSwrdWaveActor.h"
#include "GameplayTags/Tags.h"
#include "Utils/CDebugActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"

UCSpawnSwordWaveNotify::UCSpawnSwordWaveNotify()
{
	EventTag = CTags::Event::Combat::SpawnSwordWave;

#if WITH_EDITORONLY_DATA
	NotifyColor = FColor(0, 220, 255, 255); // 明亮青蓝色 (Cyan)
#endif
}

FString UCSpawnSwordWaveNotify::GetNotifyName_Implementation() const
{
	return TEXT("Spawn Sword Wave");
}

void UCSpawnSwordWaveNotify::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	if (!MeshComp) return;

	AActor* OwnerActor = MeshComp->GetOwner();
	if (!OwnerActor) return;

	// 1. 优先计算并预览生成点的 Transform (位置与朝向)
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

	// 2. 调试可视化：绘制剑气生成的立方体形状线框与朝向箭头 (自身开关开启 或 ACDebugActor 统一开启)
	const bool bActiveDebug = bDrawDebug || ACDebugActor::IsSwordWaveDebugActive(MeshComp);
	if (bActiveDebug && MeshComp->GetWorld())
	{
		UWorld* World = MeshComp->GetWorld();
		const FQuat BoxQuat = PreviewSpawnRotation.Quaternion();

		// 绘制贴合剑气形状的立方体线框
		DrawDebugBox(
			World,
			PreviewSpawnLocation,
			DebugBoxExtent,
			BoxQuat,
			DebugBoxColor,
			false,
			DebugDrawDuration,
			0,
			DebugLineThickness
		);

		// 绘制剑气发射前向箭头
		const FVector ForwardDirection = PreviewSpawnRotation.Vector();
		DrawDebugDirectionalArrow(
			World,
			PreviewSpawnLocation,
			PreviewSpawnLocation + ForwardDirection * (DebugBoxExtent.X + 80.0f),
			15.0f,
			DebugBoxColor,
			false,
			DebugDrawDuration,
			0,
			DebugLineThickness
		);

		// 标注调试文字
		DrawDebugString(
			World,
			PreviewSpawnLocation + FVector(0.0f, 0.0f, DebugBoxExtent.Z + 15.0f),
			FString::Printf(TEXT("Spawn Sword Wave (Socket: %s)"), *DirectSpawnSocketName.ToString()),
			nullptr,
			DebugBoxColor,
			DebugDrawDuration,
			true,
			1.1f
		);
	}

	// 仅在权威端（服务器 / 单机）执行生成与事件派发，避免多端重复生成弹道
	if (!OwnerActor->HasAuthority()) return;

	bool bHandledByGAS = false;

	// 3. 尝试通过 GAS 发送 GameplayEvent，由当前正在运行的 UCWaveAttack GA 接收并处理生成
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor);
	if (ASC && EventTag.IsValid())
	{
		FGameplayEventData Payload;
		Payload.EventTag = EventTag;
		Payload.Instigator = OwnerActor;
		Payload.Target = OwnerActor;
		Payload.ContextHandle = ASC->MakeEffectContext();

		ASC->HandleGameplayEvent(EventTag, &Payload);
		bHandledByGAS = true;
	}

	// 4. 独立直出备用模式 (如果开启且没有 GAS 处理或作为独立通知)
	if (bDirectSpawnIfNoGAS && !bHandledByGAS && DirectSwordWaveClass)
	{
		UWorld* World = OwnerActor->GetWorld();
		if (!World) return;

		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = OwnerActor;
		SpawnParams.Instigator = Cast<APawn>(OwnerActor);
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		if (ACSwrdWaveActor* Wave = World->SpawnActor<ACSwrdWaveActor>(DirectSwordWaveClass, PreviewSpawnLocation, PreviewSpawnRotation, SpawnParams))
		{
			FCDamageEffectParams Params;
			Params.SourceActor = OwnerActor;
			Params.BaseDamage = DirectBaseDamage;
			Params.ChargeMultiplier = 1.0f;
			Wave->InitializeSwordWave(Params);
		}
	}
}
