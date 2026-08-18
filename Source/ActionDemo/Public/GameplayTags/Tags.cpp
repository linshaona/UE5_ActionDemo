#include "GameplayTags/Tags.h"


namespace Tags
{
	namespace Abilities
	{
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(ActivateOnGiven,"Tags.Abilities.ActivateOnGiven","Activate on Given Ability");
		namespace State
		{
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Invincible,"Tags.Abilities.State.Invincible","Invincible Tag");
		}
		
		namespace Player
		{
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Dodge,"Tags.Abilities.Player.Dodge","Dodge Tag");
		}
	}
}
