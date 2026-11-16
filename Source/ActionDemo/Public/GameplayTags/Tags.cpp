#include "GameplayTags/Tags.h"


namespace CTags
{
	namespace Status
	{
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(Alive,"CTags.Status.Alive","Alive Tag");
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(Dead,"CTags.Status.Dead","Dead Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(AwaitBattle,"CTags.Status.AwaitBattle","Await Battle Tag (pre-placed region enemy: AI / ability / damage are frozen until combat starts)");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(HitReactOverlay,"CTags.Status.HitReactOverlay","HitReact Overlay Flag (伤害库随受击 Cue 下发的叠加标记：受击 Cue 用 Montage_Play(bStopAllMontages=false) 播受击蒙太奇——PlayAnimMontage 默认全停所有蒙太奇会把攻击蒙太奇顶掉令攻击 GA 被动终止，槽位无关)");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Drinking,"CTags.Status.Drinking","Drinking Potion Tag：喝药 GA 激活期间持有，互斥闸（连按/换键连喝拒绝再激活）");
	}

	namespace Abilities
	{
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(ActivateOnGiven,"CTags.Abilities.ActivateOnGiven","Activate on Given Ability");
		namespace State
		{
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Invincible,"CTags.Abilities.State.Invincible","Invincible Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(PerfectDodge,"CTags.Abilities.State.PerfectDodge","Perfect Dodge State Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Knockdown,"CTags.Abilities.State.Knockdown","Knockdown State Tag (击飞+起身全程：无敌 + 阻断其他技能激活)");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(KnockupImmune,"CTags.Abilities.State.KnockupImmune","Knockup Immune State Tag (免疫击飞：击飞/吹飞位移与击飞Cue不施加、空中Heavy不升级，受击表现退化为Heavy级，伤害照常结算；由GE授予，见 CCombatDamageLibrary 击飞分支)");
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
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(WaveAttack,"CTags.Abilities.Player.WaveAttack","Wave Attack Tag");
		}

		namespace Enemy
		{
			namespace NormalEnemy
			{
				namespace Attack
				{
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(Normal,"CTags.Abilities.Enemy.NormalEnemy.Normal","Normal Attack A");
				}
			}

			namespace Area1
			{
				namespace Boss
				{
					namespace Melee
					{
						UE_DEFINE_GAMEPLAY_TAG_COMMENT(M01,"CTags.Abilities.Enemy.Area1.Boss.Melee.M01","Area1 Boss melee attack variant 01");
						UE_DEFINE_GAMEPLAY_TAG_COMMENT(M02,"CTags.Abilities.Enemy.Area1.Boss.Melee.M02","Area1 Boss melee attack variant 02");
						UE_DEFINE_GAMEPLAY_TAG_COMMENT(DistantP1,"CTags.Abilities.Enemy.Area1.Boss.Melee.Distant.P1","Area1 Boss dash-in attack variant 1 (gap closer via Root Motion Source)");
						UE_DEFINE_GAMEPLAY_TAG_COMMENT(DistantP2,"CTags.Abilities.Enemy.Area1.Boss.Melee.Distant.P2","Area1 Boss dash-in attack variant 2 (gap closer via Root Motion Source)");
					}

					// 远程池（玩家拉开距离时的远程压制）
					namespace Ranged
					{
						UE_DEFINE_GAMEPLAY_TAG_COMMENT(RemoteATK,"CTags.Abilities.Enemy.Area1.Boss.Ranged.RemoteATK","Area1 Boss ranged attack: capsule damage zone advancing forward over time (shockwave-style)");
					}

					namespace Special
					{
						UE_DEFINE_GAMEPLAY_TAG_COMMENT(Blast,"CTags.Abilities.Enemy.Area1.Boss.Special.Blast","Area1 Boss special blast attack");
					}
				}

				namespace Enemy_Melee_Dark
				{
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(Normal,"CTags.Abilities.Enemy.Area1.Enemy_Melee_Dark.Normal","Area1 Dark Melee Minion Attack");
				}

				namespace Enemy_Range_light
				{
					UE_DEFINE_GAMEPLAY_TAG_COMMENT(Normal,"CTags.Abilities.Enemy.Area1.Enemy_Range_light.Normal","Area1 Light Ranged Minion Attack");
				}
			}

				// 区域2 双 Boss：Crunch（近战）与 Wraith（远程）
				namespace Area2
				{
					// 区域2 近战 Boss（Crunch）
					namespace Crunch
					{
						namespace Melee
						{
							UE_DEFINE_GAMEPLAY_TAG_COMMENT(Combo01,"CTags.Abilities.Enemy.Area2.Crunch.Melee.Combo01","Area2 Crunch melee combo attack 01");
							UE_DEFINE_GAMEPLAY_TAG_COMMENT(Combo02,"CTags.Abilities.Enemy.Area2.Crunch.Melee.Combo02","Area2 Crunch melee combo attack 02");
							UE_DEFINE_GAMEPLAY_TAG_COMMENT(Combo03,"CTags.Abilities.Enemy.Area2.Crunch.Melee.Combo03","Area2 Crunch melee combo attack 03");
							UE_DEFINE_GAMEPLAY_TAG_COMMENT(HeavyATK,"CTags.Abilities.Enemy.Area2.Crunch.Melee.HeavyATK","Area2 Crunch heavy melee attack (knockdown)");
							UE_DEFINE_GAMEPLAY_TAG_COMMENT(UpperATK,"CTags.Abilities.Enemy.Area2.Crunch.Melee.UpperATK","Area2 Crunch uppercut launcher (knockup)");
						}

						namespace Dash
						{
							UE_DEFINE_GAMEPLAY_TAG_COMMENT(Dashing,"CTags.Abilities.Enemy.Area2.Crunch.Dash.Dashing","Area2 Crunch dash attack (arc gap closer)");
						}

						namespace Ranged
						{
							UE_DEFINE_GAMEPLAY_TAG_COMMENT(RangeATK,"CTags.Abilities.Enemy.Area2.Crunch.Ranged.RangeATK","Area2 Crunch ranged poke (player keeping distance)");
						}
					}

					// 区域2 远程 Boss（Wraith）
					namespace Wraith
					{
						namespace Ranged
						{
							UE_DEFINE_GAMEPLAY_TAG_COMMENT(Primary,"CTags.Abilities.Enemy.Area2.Wraith.Ranged.Primary","Area2 Wraith primary shot");
							UE_DEFINE_GAMEPLAY_TAG_COMMENT(PrimaryFast,"CTags.Abilities.Enemy.Area2.Wraith.Ranged.PrimaryFast","Area2 Wraith fast primary shot");
							UE_DEFINE_GAMEPLAY_TAG_COMMENT(HeavyPrimary,"CTags.Abilities.Enemy.Area2.Wraith.Ranged.HeavyPrimary","Area2 Wraith heavy primary shot");
							UE_DEFINE_GAMEPLAY_TAG_COMMENT(RemoteExplore,"CTags.Abilities.Enemy.Area2.Wraith.Ranged.RemoteExplore","Area2 Wraith impact-fuse explosive shot (explodes on hit)");
							UE_DEFINE_GAMEPLAY_TAG_COMMENT(MiddleExplore,"CTags.Abilities.Enemy.Area2.Wraith.Ranged.MiddleExplore","Area2 Wraith distance-fuse area cannon (air burst at mid range)");
						}

						namespace Melee
						{
							UE_DEFINE_GAMEPLAY_TAG_COMMENT(Protect,"CTags.Abilities.Enemy.Area2.Wraith.Melee.Protect","Area2 Wraith melee counter attack (player in melee range)");
							UE_DEFINE_GAMEPLAY_TAG_COMMENT(PrimaryProtect,"CTags.Abilities.Enemy.Area2.Wraith.Melee.PrimaryProtect","Area2 Wraith melee counter attack variant 2");
						}
					}
				}
		}
	}

	namespace Cooldown
	{
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(WaveAttack,"CTags.Cooldown.WaveAttack","Wave Attack Cooldown Tag");
	}

	namespace Input
	{
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(Jump,"CTags.Input.Jump","Jump Tag");
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(Dodge,"CTags.Input.Dodge","Dodge Tag");
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(Sprint,"CTags.Input.Sprint","Sprint Tag");
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(NormalAttack,"CTags.Input.NormalAttack","Normal Attack Tag");
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(HeavyAttack,"CTags.Input.HeavyAttack","Heavy Attack Tag");
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(WaveAttack,"CTags.Input.WaveAttack","Wave Attack Tag");
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(DrinkHpPotion,"CTags.Input.DrinkHpPotion","Drink HP Potion Tag");
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(DrinkManaPotion,"CTags.Input.DrinkManaPotion","Drink Mana Potion Tag");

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
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Sprinting,"CTags.Action.State.Sprinting","Sprinting Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Falling,"CTags.Action.State.Falling","Falling Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attacking,"CTags.Action.State.Attacking","Attacking Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(HeavyAttacking,"CTags.Action.State.HeavyAttacking","HeavyAttacking Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(WaveAttacking,"CTags.Action.State.WaveAttacking","WaveAttacking Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(HitReacting,"CTags.Action.State.HitReacting","HitReacting Tag：受击硬直状态，期间阻断其他技能（仅 Window.Cancel 窗口内允许闪避取消后摇，GA_Dead/UCPoiseBreak 豁免）");
		}
	}

	namespace Window
	{
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(Combat,"CTags.Window.Combat","CombatWindow Tag");
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(PreInput,"CTags.Window.PreInput","PreInputWindow Tag");
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cancel,"CTags.Window.Cancel","CancelWindow Tag：闪避取消窗口，窗口期内仅允许闪避取消当前攻击（移动取消使用 Window.MoveCancel，两者为兄弟标签勿混淆层级匹配）");
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(MoveCancel,"CTags.Window.MoveCancel","MoveCancelWindow Tag：移动取消窗口，窗口期内允许移动输入取消当前攻击后摇并恢复自由移动");
		UE_DEFINE_GAMEPLAY_TAG_COMMENT(Interruptible,"CTags.Window.Interruptible","InterruptibleWindow Tag：攻击可打断窗口，攻击蒙太奇（通常前摇段）由 UCInterruptibleWindow 赋予；硬直保护角色（bAttackHitArmor，Boss 默认开）攻击期间默认不受击打断，仅此窗口内可被打断（兄弟层级，勿作 Cancel 子标签）");
	}

	namespace Event
	{
		namespace Combat
		{
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Hit,"CTags.Event.Combat.Hit","Hit Event Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Miss,"CTags.Event.Combat.Miss","Miss Event Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(SpawnSwordWave,"CTags.Event.Combat.SpawnSwordWave","Spawn Sword Wave Event Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(SpawnProjectile,"CTags.Event.Combat.SpawnProjectile","Spawn Projectile Event Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(PerfectDodgeTriggered,"CTags.Event.Combat.PerfectDodgeTriggered","Perfect Dodge Triggered Event Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Dead,"CTags.Event.Combat.Dead","Combat Death Event Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Blast,"CTags.Event.Combat.Blast","Boss Blast Impact Frame Event Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(PoiseBreak,"CTags.Event.Combat.PoiseBreak","Poise Break Event: dispatched by the attribute set when Poise is driven to 0 by a damage GE; GA_PoiseBreak activates via AbilityTriggers");
		}

		namespace Potion
		{
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Apply,"CTags.Event.Potion.Apply","Potion Apply Event Tag：喝药蒙太奇生效帧（仰头吞咽）由 UCNotify_SendGameplayEvent 发出，喝药 GA 监听后在服务器结算扣库存+施加回复 GE（被打断则事件不发=不扣药不加血）");
		}
	}

	namespace Data
	{
		namespace Damage
		{
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Base, "CTags.Data.Damage.Base", "Base Damage Motion Value");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(ChargeMultiplier, "CTags.Data.Damage.ChargeMultiplier", "Charge Damage Multiplier");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Poise, "CTags.Data.Damage.Poise", "Poise / Stagger Damage");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(HitReaction, "CTags.Data.Damage.HitReaction", "Hit Reaction Level (EHitReactionLevel) carried with the damage spec");
		}
		namespace Poise
		{
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Recover, "CTags.Data.Poise.Recover", "Poise Reset Amount (SetByCaller): GA_PoiseBreak injects -MaxPoise through UCKnockdownRecover to clear the accumulated poise the moment it breaks");
		}
		namespace Cooldown
		{
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Duration, "CTags.Data.Cooldown.Duration", "Cooldown Duration Data Tag");
		}
	}

	namespace GameplayCue
	{
		namespace Combat
		{
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(HitReact, "GameplayCue.Combat.HitReact", "Hit React GameplayCue Tag (parent fallback tag, not dispatched directly)");
			// 每角色类型一张受击 cue 资产，由 ACBaseCharacter::HitReactCueTag 路由派发
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(HitReactPlayer, "GameplayCue.Combat.HitReact.Player", "HitReact cue for player-type characters");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(HitReactEnemy, "GameplayCue.Combat.HitReact.Enemy", "HitReact cue for enemy-type characters");
			// Boss 骨骼独立（Boris 等），在 Enemy 下按区域细分，每区域一张 cue 资产
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(HitReactEnemyArea1Boss, "GameplayCue.Combat.HitReact.Enemy.Area1.Boss", "HitReact cue for Area1 boss characters");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(HitReactEnemyArea2Boss, "GameplayCue.Combat.HitReact.Enemy.Area2.Boss", "HitReact cue for Area2 boss characters (Crunch/Wraith)");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(WeaponTrail, "GameplayCue.Combat.WeaponTrail", "Weapon Trail GameplayCue Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(SwordWaveBurst, "GameplayCue.Combat.SwordWave.Burst", "Sword Wave Burst GameplayCue Tag");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(PerfectDodgeCue, "GameplayCue.Combat.PerfectDodge", "Perfect Dodge Visual and Audio Cue");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Dead, "GameplayCue.Combat.Dead", "Combat Death Visual Cue");
			// 每角色类型一张死亡 cue 资产，由 ACBaseCharacter::DeathCueTag 路由派发
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(DeadEnemy, "GameplayCue.Combat.Dead.Enemy", "Death cue for enemy-type characters");
			// Boss 骨骼独立（Boris 等），在 Enemy 下按区域细分，每区域一张 cue 资产
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(DeadEnemyArea1Boss, "GameplayCue.Combat.Dead.Enemy.Area1.Boss", "Death cue for Area1 boss characters");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(DeadEnemyArea2Boss, "GameplayCue.Combat.Dead.Enemy.Area2.Boss", "Death cue for Area2 boss characters (Crunch/Wraith)");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Revive, "GameplayCue.Combat.Revive", "Combat Revive Visual Cue (ragdoll exit + getup montage)");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Knockup, "GameplayCue.Combat.Knockup", "Combat Knockup cue parent tag (namespace root, not dispatched directly)");
			// 每角色类型一张击飞 cue 资产，由 ACBaseCharacter::KnockupCueTag 路由派发
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(KnockupPlayer, "GameplayCue.Combat.Knockup.Player", "Knockup cue for player-type characters");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(KnockupEnemy, "GameplayCue.Combat.Knockup.Enemy", "Knockup cue for enemy-type characters");
			// Boss 骨骼独立（Boris 等），在 Enemy 下按区域细分，每区域一张 cue 资产
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(KnockupEnemyArea1Boss, "GameplayCue.Combat.Knockup.Enemy.Area1.Boss", "Knockup cue for Area1 boss characters");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(KnockupEnemyArea2Boss, "GameplayCue.Combat.Knockup.Enemy.Area2.Boss", "Knockup cue for Area2 boss characters (Crunch/Wraith)");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(Knockdown, "GameplayCue.Combat.Knockdown", "Poise Break Knockdown cue parent tag (namespace root, not dispatched directly)");
			// 每角色类型一张破韧倒地 cue 资产，由 ACBaseCharacter::KnockdownCueTag 路由派发
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(KnockdownPlayer, "GameplayCue.Combat.Knockdown.Player", "Poise Break Knockdown cue for player-type characters");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(KnockdownEnemy, "GameplayCue.Combat.Knockdown.Enemy", "Poise Break Knockdown cue for enemy-type characters");
			// Boss 骨骼独立，在 Enemy 下按区域细分，每区域一张 cue 资产
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(KnockdownEnemyArea1Boss, "GameplayCue.Combat.Knockdown.Enemy.Area1.Boss", "Poise Break Knockdown cue for Area1 boss characters");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(KnockdownEnemyArea2Boss, "GameplayCue.Combat.Knockdown.Enemy.Area2.Boss", "Poise Break Knockdown cue for Area2 boss characters (Crunch/Wraith)");
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(SwitchMode, "GameplayCue.Combat.SwitchMode", "Switch Weapon Mode GameplayCue Tag");
			// 喝药蒙太奇表现 cue：ServerOnly GA 服务器激活时 ExecuteGameplayCue 广播，各端静态 cue 本地播蒙太奇
			// （绕开 ServerOnly GA 的 PlayMontageAndWait ASC 动画复制链——ASC 挂 PlayerState 时该链对远端 pawn 不可靠）
			UE_DEFINE_GAMEPLAY_TAG_COMMENT(DrinkPotion, "GameplayCue.Combat.DrinkPotion", "Drink Potion Montage GameplayCue Tag (montage via Parameters.SourceObject)");
		}
	}
}
