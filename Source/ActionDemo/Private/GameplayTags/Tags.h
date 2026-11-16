#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

namespace CTags
{
	namespace Status
	{
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(Alive);
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(Dead);
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(AwaitBattle);
		// 受击叠加标记：伤害库随受击 Cue 参数 AggregatedTargetTags 下发（服务器单点判定）——
		// 目标处于攻击硬直保护（bAttackHitArmor 且不在可打断窗口），受击 Cue 收到此标记时
		// 用 Montage_Play(bStopAllMontages=false) 播受击蒙太奇：ACharacter::PlayAnimMontage 默认
		// 会全停角色身上所有蒙太奇（与槽位无关），会把攻击蒙太奇顶掉、令攻击 GA 被动终止
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitReactOverlay);
		// 喝药进行中：喝药 GA 激活期间持有（ActivationOwnedTags），互斥闸——同键连按/换键连喝拒绝再激活
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(Drinking);
	}

	namespace Abilities
	{
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(ActivateOnGiven);

		namespace State
		{
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Invincible);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(PerfectDodge);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Knockdown);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(KnockupImmune);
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
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(WaveAttack);
		}
		namespace Enemy
		{
			namespace NormalEnemy
			{
				namespace Attack
				{
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(Normal);
				}
			}

			// 区域化敌人技能 tag：每个讨伐区域一个命名空间，区域间互不干扰、可整区匹配
			namespace Area1
			{
				// 区域1 Boss：招式按攻击池再分一层（近战池/远程池/特殊技）
				namespace Boss
				{
					namespace Melee
					{
						UE_DECLARE_GAMEPLAY_TAG_EXTERN(M01);
						UE_DECLARE_GAMEPLAY_TAG_EXTERN(M02);
						// 突进拉近攻击（动画本体无 root motion，位移走 Root Motion Source）
						UE_DECLARE_GAMEPLAY_TAG_EXTERN(DistantP1);
						UE_DECLARE_GAMEPLAY_TAG_EXTERN(DistantP2);
					}

					// 远程池（玩家拉开距离时的远程压制：胶囊判定区随时间前向推进，同冲击波推进模式）
					namespace Ranged
					{
						UE_DECLARE_GAMEPLAY_TAG_EXTERN(RemoteATK);
					}

					// 特殊技池（Boss 爆发等）
					namespace Special
					{
						UE_DECLARE_GAMEPLAY_TAG_EXTERN(Blast);
					}
				}

				// 区域1 暗系近战小兵
				namespace Enemy_Melee_Dark
				{
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(Normal);
				}

				// 区域1 光系远程小兵
				namespace Enemy_Range_light
				{
					UE_DECLARE_GAMEPLAY_TAG_EXTERN(Normal);
				}
			}

				// 区域2 双 Boss：Crunch（近战）与 Wraith（远程），招式按攻击池再分层
				namespace Area2
				{
					// 区域2 近战 Boss（Crunch）
					namespace Crunch
					{
						// 近战池：三连段 + 重击 + 上挑
						namespace Melee
						{
							UE_DECLARE_GAMEPLAY_TAG_EXTERN(Combo01);
							UE_DECLARE_GAMEPLAY_TAG_EXTERN(Combo02);
							UE_DECLARE_GAMEPLAY_TAG_EXTERN(Combo03);
							UE_DECLARE_GAMEPLAY_TAG_EXTERN(HeavyATK);
							UE_DECLARE_GAMEPLAY_TAG_EXTERN(UpperATK);
						}

						// 突进池
						namespace Dash
						{
							UE_DECLARE_GAMEPLAY_TAG_EXTERN(Dashing);
						}

						// 远程池（玩家拉开距离时的远程戳）
						namespace Ranged
						{
							UE_DECLARE_GAMEPLAY_TAG_EXTERN(RangeATK);
						}
					}

					// 区域2 远程 Boss（Wraith）
					namespace Wraith
					{
						// 远程池：三档弹幕 + 命中即炸范围弹 + 定距空爆范围炮
						namespace Ranged
						{
							UE_DECLARE_GAMEPLAY_TAG_EXTERN(Primary);
							UE_DECLARE_GAMEPLAY_TAG_EXTERN(PrimaryFast);
							UE_DECLARE_GAMEPLAY_TAG_EXTERN(HeavyPrimary);
							UE_DECLARE_GAMEPLAY_TAG_EXTERN(RemoteExplore);
							UE_DECLARE_GAMEPLAY_TAG_EXTERN(MiddleExplore);
						}

						// 近身反制近战池
						namespace Melee
						{
							UE_DECLARE_GAMEPLAY_TAG_EXTERN(Protect);
							UE_DECLARE_GAMEPLAY_TAG_EXTERN(PrimaryProtect);
						}
					}
				}
		}
	}

	namespace Cooldown
	{
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(WaveAttack);
	}

	namespace Input
	{
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(Jump);
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(Dodge);
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(Sprint);
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(NormalAttack);
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(HeavyAttack);
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(WaveAttack);
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(DrinkHpPotion);
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(DrinkManaPotion);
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
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Sprinting);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Falling);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attacking);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(HeavyAttacking);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(WaveAttacking);
			// 受击硬直状态窗口：由受击蒙太奇上的 UCHitReactWindow ANS 在窗口期内赋予，
			// 期间阻断所有主动技能（含普攻/剑气/重击/跳跃/冲刺等），仅在受击取消窗口
			// (Window.Cancel) 内允许闪避取消后摇（GA_Dead 与 UCPoiseBreak 豁免）
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitReacting);
		}
	}

	namespace Window
	{
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(Combat);
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(PreInput);
		// 闪避取消窗口：攻击蒙太奇中由 UCCancelWindow ANS 在窗口期内赋予角色，
		// 攻击进行中仅当存在此标签才允许闪避 (UCCombatComponent::DoDodge) 取消当前攻击
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cancel);
		// 移动取消窗口：攻击蒙太奇中由 UCMoveCancelWindow ANS 在窗口期内赋予角色，
		// 攻击进行中输入移动 (ACPlayerCharacter::Move) 即取消当前攻击后摇并恢复自由移动。
		// 注意：必须与 Cancel 保持兄弟层级——HasMatchingGameplayTag 为层级匹配，
		// 若作为 Cancel 子标签会让闪避闸门在移动取消窗口内误通过
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(MoveCancel);
		// 攻击可打断窗口：攻击蒙太奇中由 UCInterruptibleWindow ANS 在窗口期内（通常摆前摇段）
		// 赋予角色。硬直保护角色（CBaseEnemyCharacter::bAttackHitArmor，Boss 默认开）攻击期间
		// 默认不受击打断，仅当存在此标签才可被打断（伤害库取消攻击 + 受击表现）。
		// 同样必须与 Cancel/MoveCancel 保持兄弟层级，防层级匹配误伤其他窗口闸门
		UE_DECLARE_GAMEPLAY_TAG_EXTERN(Interruptible);
	}

	namespace Event
	{
		namespace Combat
		{
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Hit);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Miss);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(SpawnSwordWave);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(SpawnProjectile);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(PerfectDodgeTriggered);
			// 死亡事件：由属性集在服务端血量归零时派发，EventMagnitude 携带致死伤害量
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Dead);
			// Boss 爆发技冲击帧事件：蒙太奇内 AN_SendEventToActor 发出，UCSecondaryBlast 监听后统一结算
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Blast);
			// 破韧事件：由属性集在服务端检测到韧性被扣至 0 后派发，GA_PoiseBreak 经 AbilityTriggers 激活
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(PoiseBreak);
		}

		namespace Potion
		{
			// 喝药生效帧事件：蒙太奇内 UCNotify_SendGameplayEvent 发出，喝药 GA 监听后在服务器结算扣库存+施加回复 GE
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Apply);
		}
	}

	namespace Data
	{
		namespace Damage
		{
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Base);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(ChargeMultiplier);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Poise);
			// 受击等级 (EHitReactionLevel)：随伤害 Spec 注入，致死结算时用于判定大击杀死亡
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitReaction);
		}
		// 破韧清零：GA_PoiseBreak 破韧瞬间经 UCKnockdownRecover GE 注入 -MaxPoise 清零韧性累加值
		namespace Poise
		{
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Recover);
		}
		namespace Cooldown
		{
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Duration);
		}
	}

	namespace GameplayCue
	{
		namespace Combat
		{
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitReact);
			// 受击表现 Cue 子标签：每角色类型一张 cue 资产（GC_Combat_HitReact_Player/Enemy），
			// 由 ACBaseCharacter::HitReactCueTag 路由派发；父标签保留为未配置角色的兜底
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitReactPlayer);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitReactEnemy);
			// Boss 骨骼独立（Boris 等），在 Enemy 下按区域细分：Enemy.Area1.Boss、Enemy.Area2.Boss…，
			// 每区域一张 cue 资产（GC_Combat_HitReact_Boss_Area1）
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitReactEnemyArea1Boss);
			// 区域2 双 Boss（Crunch/Wraith）受击 cue：每区域一张 cue 资产，BP 里手动指定
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitReactEnemyArea2Boss);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(WeaponTrail);
			// 喝药蒙太奇表现 cue：ServerOnly GA 服务器激活时 ExecuteGameplayCue 广播，各端静态 cue 本地播蒙太奇
			// （绕开 ServerOnly GA 的 PlayMontageAndWait ASC 动画复制链——ASC 挂 PlayerState 时该链对远端 pawn 不可靠）
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(DrinkPotion);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(SwordWaveBurst);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(PerfectDodgeCue);
			// 死亡表现 Cue：全端本地播放死亡蒙太奇并进布娃娃
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Dead);
			// 死亡表现 Cue 子标签：每角色类型一张 cue 资产（GC_Combat_Dead_Enemy 等），
			// 由 ACBaseCharacter::DeathCueTag 路由派发；父标签保留为玩家/未配置角色的兜底
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(DeadEnemy);
			// Boss 骨骼独立（Boris 等），在 Enemy 下按区域细分，每区域一张 cue 资产
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(DeadEnemyArea1Boss);
			// 区域2 双 Boss（Crunch/Wraith）死亡 cue：每区域一张 cue 资产，BP 里手动指定
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(DeadEnemyArea2Boss);
			// 复活表现 Cue：全端本地退出布娃娃并播放起身蒙太奇（服务器 ExecuteGameplayCue 分发）
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Revive);
			// 击飞表现 Cue：父标签/命名空间根，伤害库不再直接派发——按角色类型的子标签路由
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Knockup);
			// 击飞表现 Cue 子标签：每角色类型一张 cue 资产（GC_Combat_Knockup_Player/Enemy），
			// 由 ACBaseCharacter::KnockupCueTag 路由派发
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(KnockupPlayer);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(KnockupEnemy);
			// Boss 骨骼独立（Boris 等），在 Enemy 下按区域细分：Enemy.Area1.Boss、Enemy.Area2.Boss…，
			// 每区域一张 cue 资产（GC_Knockup_Boris）
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(KnockupEnemyArea1Boss);
			// 区域2 双 Boss（Crunch/Wraith）击飞 cue：每区域一张 cue 资产，BP 里手动指定
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(KnockupEnemyArea2Boss);
			// 破韧倒地表现 Cue：父标签/命名空间根，GA_PoiseBreak 不直接派发——按角色类型的子标签路由
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(Knockdown);
			// 破韧倒地表现 Cue 子标签：每角色类型一张 cue 资产（GC_Combat_Knockdown_Player/Enemy），
			// 由 ACBaseCharacter::KnockdownCueTag 路由派发
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(KnockdownPlayer);
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(KnockdownEnemy);
			// Boss 骨骼独立，在 Enemy 下按区域细分，每区域一张 cue 资产（GC_Knockdown_Boris）
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(KnockdownEnemyArea1Boss);
			// 区域2 双 Boss（Crunch/Wraith）破韧倒地 cue：每区域一张 cue 资产，BP 里手动指定
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(KnockdownEnemyArea2Boss);
			// 切换武器模式表现 Cue
			UE_DECLARE_GAMEPLAY_TAG_EXTERN(SwitchMode);
		}
	}
}
