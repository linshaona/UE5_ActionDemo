#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

namespace Tags
{
	namespace Abilities
	{
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(ActivateOnGiven);

		namespace  State
		{
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Invincible);
		}
		
		namespace Player
		{
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Dodge);
		}
	}
}
