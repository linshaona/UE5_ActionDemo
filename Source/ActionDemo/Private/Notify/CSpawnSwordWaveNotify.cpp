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

	bool bHandledByGAS = false;

	// 3. 通过角色的 ASC 发送 GameplayEvent，由当前运行的 UCWaveAttack GA 接收并处理生成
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

		// 触发剑气出招斩击瞬间的 Burst GameplayCue
		FGameplayCueParameters CueParams;
		CueParams.Instigator = OwnerActor;
		CueParams.Location = PreviewSpawnLocation;
		CueParams.Normal = PreviewSpawnRotation.Vector();
		ASC->ExecuteGameplayCue(CTags::GameplayCue::Combat::SwordWaveBurst, CueParams);

		// UE_LOG(LogTemp, Log, TEXT("[%s] UCSpawnSwordWaveNotify: Sent GameplayEvent '%s' to ASC (HandledCount: %d)."),
			//*GetNameSafe(OwnerActor), *EventTag.ToString(), HandledCount);
	}
	else
	{
		 // UE_LOG(LogTemp, Warning, TEXT("[%s] UCSpawnSwordWaveNotify: Failed to send event! ASC: %s, EventTag: %s"),
			// *GetNameSafe(OwnerActor), ASC ? TEXT("Valid") : TEXT("Null"), *EventTag.ToString());
	}

	// 4. 独立直出备用模式 (仅在权威端且未通过 GAS 处理时直接生成)
	if (bDirectSpawnIfNoGAS && !bHandledByGAS && DirectSwordWaveClass.Get() && OwnerActor->HasAuthority())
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
