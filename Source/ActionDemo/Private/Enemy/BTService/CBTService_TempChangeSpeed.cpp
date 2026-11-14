// make by linshao

#include "Enemy/BTService/CBTService_TempChangeSpeed.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
struct FBTTempChangeSpeedMemory
{
	TWeakObjectPtr<UCharacterMovementComponent> Movement;
	float SavedMaxWalkSpeed = 0.0f;
};
}

UCBTService_TempChangeSpeed::UCBTService_TempChangeSpeed()
{
	NodeName = TEXT("TempChangeSpeed");
	bNotifyBecomeRelevant = true;
	bNotifyCeaseRelevant = true;
	bNotifyTick = false;
	bNotifyOnSearch = false;
}

uint16 UCBTService_TempChangeSpeed::GetInstanceMemorySize() const
{
	return sizeof(FBTTempChangeSpeedMemory);
}

void UCBTService_TempChangeSpeed::InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory,
	EBTMemoryInit::Type InitType) const
{
	InitializeNodeMemory<FBTTempChangeSpeedMemory>(NodeMemory, InitType);
}

void UCBTService_TempChangeSpeed::CleanupMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory,
	EBTMemoryClear::Type CleanupType) const
{
	CleanupNodeMemory<FBTTempChangeSpeedMemory>(NodeMemory, CleanupType);
}

void UCBTService_TempChangeSpeed::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Super::OnBecomeRelevant(OwnerComp, NodeMemory);

	const AAIController* Controller = OwnerComp.GetAIOwner();
	const ACharacter* Character = Controller ? Cast<ACharacter>(Controller->GetPawn()) : nullptr;
	UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Movement)
	{
		return;
	}

	FBTTempChangeSpeedMemory& Memory = *CastInstanceNodeMemory<FBTTempChangeSpeedMemory>(NodeMemory);
	Memory.Movement = Movement;
	Memory.SavedMaxWalkSpeed = Movement->MaxWalkSpeed;
	Movement->MaxWalkSpeed = FMath::Max(0.0f, TargetSpeed);
}

void UCBTService_TempChangeSpeed::OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	FBTTempChangeSpeedMemory& Memory = *CastInstanceNodeMemory<FBTTempChangeSpeedMemory>(NodeMemory);
	if (UCharacterMovementComponent* Movement = Memory.Movement.Get())
	{
		Movement->MaxWalkSpeed = Memory.SavedMaxWalkSpeed;
	}
	Memory.Movement.Reset();

	Super::OnCeaseRelevant(OwnerComp, NodeMemory);
}
