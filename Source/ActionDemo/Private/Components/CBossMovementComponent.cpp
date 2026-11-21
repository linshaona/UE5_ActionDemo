// make by linshao

#include "Components/CBossMovementComponent.h"

#include "Character/CPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"

void UCBossMovementComponent::SimulatedTick(float DeltaSeconds)
{
	UCapsuleComponent* Capsule = CharacterOwner ? CharacterOwner->GetCapsuleComponent() : nullptr;
	if (!Capsule || CharacterOwner->GetLocalRole() != ROLE_SimulatedProxy)
	{
		Super::SimulatedTick(DeltaSeconds);
		return;
	}

	// A client can temporarily see a player inside the boss during predicted rolls
	// or replicated dashes. Leave their contact resolution to the server. An ignore
	// on this sweep still lets the player's own movement hit the boss capsule.
	TArray<ACPlayerCharacter*, TInlineAllocator<4>> AddedIgnores;
	for (TActorIterator<ACPlayerCharacter> It(GetWorld()); It; ++It)
	{
		ACPlayerCharacter* Player = *It;
		if (!Capsule->GetMoveIgnoreActors().Contains(Player))
		{
			Capsule->IgnoreActorWhenMoving(Player, true);
			AddedIgnores.Add(Player);
		}
	}

	Super::SimulatedTick(DeltaSeconds);

	for (ACPlayerCharacter* Player : AddedIgnores)
	{
		Capsule->IgnoreActorWhenMoving(Player, false);
	}
}
