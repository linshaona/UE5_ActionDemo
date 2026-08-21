#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

namespace CTags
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
			
			namespace NormalAttack
			{
				namespace Mode
				{
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(A);
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(B);
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(C);
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(D);
				}
				namespace Atk_01
				{
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(A);
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(B);
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(C);
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(D);
				}
				namespace Atk_02
				{
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(A);
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(B);
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(C);
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(D);
				}
				namespace Atk_03
				{
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(A);
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(B);
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(C);
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(D);
				}
				namespace Atk_04
				{
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(A);
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(B);
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(C);
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(D);
				}
			
			}
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(HeavyAttack);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(RunAttack);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(AirAttack);
		
		}
		
	}
	namespace Input
	{
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(Jump);
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(Dodge);
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(NormalAttack);
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(HeavyAttack);
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(WaveAttack);
		namespace State
		{
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Trigger);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Complete);
		}
	}
	
	namespace Action
	{
		namespace State
		{
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Start);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Dodging);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Falling);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attacking);
		}
	}
	
	
	namespace Window
	{
		UE_DECLARE_GAMEPLAY_TAG_EXTERN (Combat);
		UE_DECLARE_GAMEPLAY_TAG_EXTERN (PreInput);
	}
	
	namespace Event
	{
		namespace Combat
		{
			UE_DECLARE_GAMEPLAY_TAG_EXTERN (Hit);
		}
	}
}
