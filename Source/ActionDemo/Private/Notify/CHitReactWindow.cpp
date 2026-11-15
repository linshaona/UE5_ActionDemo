// make by linshao

#include "Notify/CHitReactWindow.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"

namespace
{
	struct FHitReactBridgeState
	{
		bool bHeld = false;
		uint32 Serial = 0;
	};

	TMap<TWeakObjectPtr<UAbilitySystemComponent>, FHitReactBridgeState> GHitReactBridgeStates;
	uint32 GHitReactBridgeSerial = 0;

	void PruneInvalidBridgeStates()
	{
		for (auto It = GHitReactBridgeStates.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}
	}
}

UCHitReactWindow::UCHitReactWindow()
{
	// 默认添加受击硬直状态 Tag (CTags::Action::State::HitReacting)
	Tags.AddTag(CTags::Action::State::HitReacting);
}

bool UCHitReactWindow::MontageHasHitReactWindow(const UAnimMontage* Montage)
{
	if (!Montage)
	{
		return false;
	}

	for (const FAnimNotifyEvent& Event : Montage->Notifies)
	{
		if (Event.NotifyStateClass && Event.NotifyStateClass->IsA<UCHitReactWindow>())
		{
			return true;
		}
	}

	return false;
}

uint32 UCHitReactWindow::BeginPreTickBridge(UAbilitySystemComponent* ASC)
{
	if (!IsValid(ASC))
	{
		return 0;
	}

	PruneInvalidBridgeStates();

	FHitReactBridgeState& State = GHitReactBridgeStates.FindOrAdd(ASC);
	++GHitReactBridgeSerial;
	if (GHitReactBridgeSerial == 0)
	{
		GHitReactBridgeSerial = 1;
	}
	State.Serial = GHitReactBridgeSerial;

	if (!State.bHeld)
	{
		State.bHeld = true;
		ASC->AddLooseGameplayTag(CTags::Action::State::HitReacting);
	}

	return State.Serial;
}

void UCHitReactWindow::ConsumePreTickBridge(UAbilitySystemComponent* ASC)
{
	if (!IsValid(ASC))
	{
		return;
	}

	if (FHitReactBridgeState* State = GHitReactBridgeStates.Find(ASC))
	{
		if (State->bHeld)
		{
			State->bHeld = false;
			ASC->RemoveLooseGameplayTag(CTags::Action::State::HitReacting);
		}
		GHitReactBridgeStates.Remove(ASC);
	}
}

void UCHitReactWindow::ReleasePreTickBridgeIfMatches(UAbilitySystemComponent* ASC, const uint32 Serial)
{
	if (!IsValid(ASC) || Serial == 0)
	{
		return;
	}

	if (FHitReactBridgeState* State = GHitReactBridgeStates.Find(ASC))
	{
		if (State->Serial == Serial)
		{
			if (State->bHeld)
			{
				State->bHeld = false;
				ASC->RemoveLooseGameplayTag(CTags::Action::State::HitReacting);
			}
			GHitReactBridgeStates.Remove(ASC);
		}
	}
}

void UCHitReactWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration,
                                   const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	if (!MeshComp || !MeshComp->GetOwner())
	{
		return;
	}

	if (UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(MeshComp->GetOwner()))
	{
		// 先加 ANS 自身计数再消费同步桥接（计数 1 -> 2 -> 1），保证交接瞬间不跌零、不触发假移除事件
		ASC->AddLooseGameplayTags(Tags);
		if (Tags.HasTagExact(CTags::Action::State::HitReacting))
		{
			ConsumePreTickBridge(ASC);
		}
	}
}

void UCHitReactWindow::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
                                 const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);

	if (!MeshComp || !MeshComp->GetOwner())
	{
		return;
	}

	if (UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(MeshComp->GetOwner()))
	{
		ASC->RemoveLooseGameplayTags(Tags);
	}
}
