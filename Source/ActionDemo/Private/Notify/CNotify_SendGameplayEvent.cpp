// make by linshao

#include "Notify/CNotify_SendGameplayEvent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameplayTags/Tags.h"

UCNotify_SendGameplayEvent::UCNotify_SendGameplayEvent()
{
	EventTag = CTags::Event::Combat::Blast;

#if WITH_EDITORONLY_DATA
	NotifyColor = FColor(255, 140, 0, 255); // 橙色 (Orange)
#endif
}

FString UCNotify_SendGameplayEvent::GetNotifyName_Implementation() const
{
	return TEXT("Send Gameplay Event");
}

void UCNotify_SendGameplayEvent::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	if (!MeshComp)
	{
		return;
	}

	AActor* OwnerActor = MeshComp->GetOwner();
	if (!OwnerActor)
	{
		return;
	}

	// 调试标记：触发位置画球并标注事件名
	if (bDrawDebug)
	{
		if (UWorld* World = MeshComp->GetWorld())
		{
			const FVector OwnerLocation = OwnerActor->GetActorLocation();
			DrawDebugSphere(World, OwnerLocation, 20.0f, 12, DebugColor, false, DebugDrawDuration, 0, 2.0f);
			DrawDebugString(World, OwnerLocation + FVector(0.0f, 0.0f, 40.0f),
				FString::Printf(TEXT("Send GameplayEvent: %s"), *EventTag.ToString()),
				nullptr, DebugColor, DebugDrawDuration, true, 1.1f);
		}
	}

	// 通过角色 ASC 发送 GameplayEvent，由监听该 Tag 的 GA 接收处理
	if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor))
	{
		if (EventTag.IsValid())
		{
			FGameplayEventData Payload;
			Payload.EventTag = EventTag;
			Payload.Instigator = OwnerActor;
			Payload.Target = OwnerActor;
			Payload.ContextHandle = ASC->MakeEffectContext();

			ASC->HandleGameplayEvent(EventTag, &Payload);
		}
	}
}
