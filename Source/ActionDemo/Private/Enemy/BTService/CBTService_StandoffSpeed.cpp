// make by linshao

#include "Enemy/BTService/CBTService_StandoffSpeed.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
struct FBTStandoffSpeedMemory
{
	TWeakObjectPtr<UCharacterMovementComponent> Movement;
	float SavedMaxWalkSpeed = 0.0f;
};
}

UCBTService_StandoffSpeed::UCBTService_StandoffSpeed()
{
	NodeName = TEXT("Standoff Speed");
	bNotifyBecomeRelevant = true;
	bNotifyCeaseRelevant = true;
	bNotifyTick = false;
	bNotifyOnSearch = false;
}

uint16 UCBTService_StandoffSpeed::GetInstanceMemorySize() const
{
	return sizeof(FBTStandoffSpeedMemory);
}

void UCBTService_StandoffSpeed::InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory,
	EBTMemoryInit::Type InitType) const
{
	InitializeNodeMemory<FBTStandoffSpeedMemory>(NodeMemory, InitType);
}

void UCBTService_StandoffSpeed::CleanupMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory,
	EBTMemoryClear::Type CleanupType) const
{
	CleanupNodeMemory<FBTStandoffSpeedMemory>(NodeMemory, CleanupType);
}

void UCBTService_StandoffSpeed::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Super::OnBecomeRelevant(OwnerComp, NodeMemory);

	const AAIController* Controller = OwnerComp.GetAIOwner();
	const ACharacter* Character = Controller ? Cast<ACharacter>(Controller->GetPawn()) : nullptr;
	UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Movement)
	{
		return;
	}

	FBTStandoffSpeedMemory& Memory = *CastInstanceNodeMemory<FBTStandoffSpeedMemory>(NodeMemory);
	Memory.Movement = Movement;
	Memory.SavedMaxWalkSpeed = Movement->MaxWalkSpeed;
	Movement->MaxWalkSpeed = FMath::Min(Memory.SavedMaxWalkSpeed, FMath::Max(0.0f, StandoffSpeed));
}

void UCBTService_StandoffSpeed::OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	FBTStandoffSpeedMemory& Memory = *CastInstanceNodeMemory<FBTStandoffSpeedMemory>(NodeMemory);
	if (UCharacterMovementComponent* Movement = Memory.Movement.Get())
	{
		Movement->MaxWalkSpeed = Memory.SavedMaxWalkSpeed;
	}
	Memory.Movement.Reset();

	Super::OnCeaseRelevant(OwnerComp, NodeMemory);
}
