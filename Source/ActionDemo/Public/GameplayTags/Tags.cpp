#include "GameplayTags/Tags.h"


namespace CTags
{
	namespace Abilities
	{
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(ActivateOnGiven,"CTags.Abilities.ActivateOnGiven","Activate on Given Ability");
		namespace State
		{
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Invincible,"CTags.Abilities.State.Invincible","Invincible Tag");
		}
		
		namespace Player
		{
			namespace NormalAttack
			{
				namespace Mode
				{
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(A,"CTags.Abilities.Player.Mode.A","Normal Attack A");
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(B,"CTags.Abilities.Player.Mode.B","Normal Attack B");
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(C,"CTags.Abilities.Player.Mode.C","Normal Attack C");
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(D,"CTags.Abilities.Player.Mode.D","Normal Attack D");
				}
				namespace Atk_01
				{
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(A,"CTags.Abilities.Player.NormalAttack.Atk_01.A","Normal Attack A 01");
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(B,"CTags.Abilities.Player.NormalAttack.Atk_01.B","Normal Attack B 01");
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(C,"CTags.Abilities.Player.NormalAttack.Atk_01.C","Normal Attack C 01");
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(D,"CTags.Abilities.Player.NormalAttack.Atk_01.D","Normal Attack D 01");
				}
				namespace Atk_02
				{
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(A,"CTags.Abilities.Player.NormalAttack.Atk_02.A","Normal Attack A 02");
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(B,"CTags.Abilities.Player.NormalAttack.Atk_02.B","Normal Attack B 02");
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(C,"CTags.Abilities.Player.NormalAttack.Atk_02.C","Normal Attack C 02");
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(D,"CTags.Abilities.Player.NormalAttack.Atk_02.D","Normal Attack D 02");
				}
				namespace Atk_03
				{
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(A,"CTags.Abilities.Player.NormalAttack.Atk_03.A","Normal Attack A 01");
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(B,"CTags.Abilities.Player.NormalAttack.Atk_03.B","Normal Attack B 01");
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(C,"CTags.Abilities.Player.NormalAttack.Atk_03.C","Normal Attack C 01");
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(D,"CTags.Abilities.Player.NormalAttack.Atk_03.D","Normal Attack D 01");
				}
				namespace Atk_04
				{
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(A,"CTags.Abilities.Player.NormalAttack.Atk_04.A","Normal Attack A 01");
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(B,"CTags.Abilities.Player.NormalAttack.Atk_04.B","Normal Attack B 01");
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(C,"CTags.Abilities.Player.NormalAttack.Atk_04.C","Normal Attack C 01");
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(D,"CTags.Abilities.Player.NormalAttack.Atk_04.D","Normal Attack D 01");
				}
				
			}
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(HeavyAttack,"CTags.Abilities.Player.HeavyAttack","Heavy Attack Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(RunAttack,"CTags.Abilities.Player.RunAttack","Run Attack Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(AirAttack,"CTags.Abilities.Player.AirAttack","Air Attack Tag");
		}

	
	}
	namespace Input
	{
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(Jump,"CTags.Input.Jump","Jump Tag");
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(Dodge,"CTags.Input.Dodge","Dodge Tag");
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(NormalAttack,"CTags.Input.NormalAttack","Normal Attack Tag");
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(HeavyAttack,"CTags.Input.HeavyAttack","Heavy Attack Tag");
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(WaveAttack,"CTags.Input.WaveAttack","Wave Attack Tag");
		
		namespace State
		{
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Trigger,"CTags.Input.State.Trigger","Trigger Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Complete,"CTags.Input.State.Complete","Complete Tag");
		
		}
	}

	namespace Action
	{
		namespace State
		{
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Start,"CTags.Action.State.Start","Start Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Dodging,"CTags.Action.State.Dodging","Dodging Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Falling,"CTags.Action.State.Falling","Falling Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attacking,"CTags.Action.State.Attacking","Attacking Tag");
		}
	}
	
	namespace Window
	{
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(Combat,"CTags.Window.Combat","CombatWindow Tag");
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(PreInput,"CTags.Window.PreInput","PreInputWindow Tag");
		
	}
	
	namespace Event
	{
		namespace Combat
		{
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Hit,"CTags.Event.Combat.Hit","Hit Event Tag");
		}
	}
}
