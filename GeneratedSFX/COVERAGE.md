# SFX 覆盖矩阵

本文件把 `GeneratedSFX/` 里的每个音效对应到项目里的具体接入点。
**当前状态：音频已生成，尚未接到资产上**（接入需要改 GC/BP/蒙太奇资产）。

目录结构与 `GeneratedSFX/` 一一对应，全 85 条。

---

## 一、接入方式（三种，按扩展性排序）

| 目标 | 手段 | 说明 |
|---|---|---|
| Cue 类槽位（受击/死亡/破韧/复活…） | 在 `GC_*` 蓝图 CDO 里填 `USoundBase` 属性 | 现有 14 个槽位，零代码。遵守项目规则：**不在 C++ ctor 里赋值** |
| 攻击招式 | 蒙太奇 `AnimNotify_PlaySound` | 每个招式独立，可精确对齐挥击帧 |
| 远程弹体/判定物 | `BP_*` 的默认值（`MuzzleSound` 等） | `CRemoteDamageActor::BeginPlay` 已接好播放调用 |

## 二、玩家（Player 组，31 条）

### 蒙太奇 → 音效

| 蒙太奇 | 时长 | 音效 | 挂法 |
|---|---|---|---|
| `Combo_Attack_01_01_Seq_Montage` | 1.58s | `Player/SFX_Player_Swing_Light_01` | Notify（挥击帧）|
| `Combo_Attack_01_02_Seq_Montage` | 1.75s | `Swing_Light_02` | Notify |
| `Combo_Attack_01_03_Seq_Montage` | 1.87s | `Swing_Light_03` | Notify |
| `Combo_Attack_01_04_Seq_Montage` | 1.82s | `Swing_Light_04` | Notify |
| `Combo_Attack_02_01_Seq_Montage` | 1.72s | `Swing_Light_01` | Notify |
| `Combo_Attack_02_02_Seq_Montage` | 1.78s | `Swing_Light_02` | Notify |
| `Combo_Attack_02_03_Seq_Montage` | 1.67s | `Swing_Light_03` | Notify |
| `Combo_Attack_02_04_Seq_Montage` | 1.93s | `Swing_Light_04` | Notify |
| `Combo_Attack_03_01_Seq_Montage` | 1.58s | `Swing_Heavy_01` | Notify（三连末段更重）|
| `Combo_Attack_03_02_Seq_Montage` | 1.42s | `Swing_Light_02` | Notify |
| `Combo_Attack_03_03_Seq_Montage` | 1.93s | `Swing_Heavy_01` | Notify |
| `Combo_Attack_03_04_Seq_Montage` | 2.07s | `Swing_Heavy_02` | Notify |
| `Run_Attack_01_Seq_Montage` | 2.07s | `Swing_Heavy_01` | Notify |
| `AM_Attack_Air_To_Floor` | 11.15s | `Swing_Air` + 落地 `Impact_Blunt` | 两个 Notify |
| `AM_Combo_Attack_Wave` | 6.37s | `Wave_Cast` | Notify（发波帧）|
| `AM_HeavyAttack` | 19.35s | `Swing_Heavy_02` + `Charge_Loop`(循环) + `Charge_Max` + `Shockwave` | 见下 |
| `AM_Dodge_Combat` | 19.47s | `Dodge` | Notify（翻滚起手）|
| `AM_PerfectDodge_Combat` | 10.67s | `PerfectDodge` | Notify（触发帧）|
| `AM_DrinkPotion1` | 1.43s | `Drink` | Notify |
| `AM_Hit_Combat` | 3.33s | `Hit_Light_01` / `_02` | Notify（受击帧）|
| `AM_Hit_Combat_Air` | 2.40s | `Hit_Light_02` | Notify |
| `AM_Hit_Large` | 4.00s | `Hit_Heavy` | Notify |
| `AM_KnockDown` | 3.73s | `Knockdown` | Notify |
| `AM_Get_Up` | 2.17s | `GetUp` | Notify |
| `AM_Hit_Death` | 2.97s | `Death` | Notify |
| `AM_Large_Death` | 2.20s | `Death_Large` | Notify |
| `AM_KnockDownDeath` | 1.87s | `Death_Knockdown` | Notify |

### `AM_HeavyAttack` 的四个音（19.35s 演出型）

`UCHeavyAttack` 已有 `MaxChargeSound` 属性，蓄力循环需手动在 GA 里起停：
- 蓄力开始 → `SFX_Player_Charge_Loop`（**必须勾 Looping**）
- 满蓄瞬间 → `SFX_Player_Charge_Max`（走现成 `MaxChargeSound` 槽位）
- 松手挥出 → `SFX_Player_Swing_Heavy_02`
- 震波生成 → `SFX_Player_Shockwave`

### Cue 槽位

| Cue 资产 | 属性 | 音效 |
|---|---|---|
| `GC_Combat_HitReact` | `HitSound` | `Hit_Light_01`（重受击可换 `Hit_Heavy`）|
| `GC_Death` | `DeathSound` | `Death` / `Death_Large` |
| `GC_Combat_Knockdown_Player` | `KnockdownSound` | `Knockdown` |
| `GC_Combat_Knockup_Player` | `KnockupSound` | `Knockup` |
| `GC_Combat_Revive` | `ReviveSound` | `Revive` |
| `GC_Combat_DrinkPotion` | `HealSound` | `Drink` |
| `GC_PerfectDodge` | `PerfectDodgeSound` | `PerfectDodge` |
| `GC_WeaponSwitchMode` | `SwitchSound` | `WeaponSwitch_Blue/White/Yellow`（按当前色）|

---

## 三、Boris（Area1_Boris 组，11 条）

| 蒙太奇 | 时长 | 音效 | 说明 |
|---|---|---|---|
| `GB_Primary_A_Montage` | 1.13s | `SFX_Boris_Swing_01` | 近战连段 A |
| `GB_Primary_B_Montage` | 1.13s | `SFX_Boris_Swing_02` | 近战连段 B |
| `AM_DistantATK_P1` | 2.13s | `Swing_01` + `Impact_Fist` | |
| `AM_DistantATK_P2` | 2.33s | `Swing_02` + `Impact_Blade` | |
| `AM_SecondaryAbility` | 3.00s | `SFX_Boris_Slam` | 二段爆 |
| `AM_RemoteATK` | 3.00s | `SFX_Boris_Roar_Cone` | 锥形咆哮波 |
| `AM_Warning` | 2.00s | `SFX_Boris_Warning` | 预警/telegraph |
| `AM_HitReact_Boris` | 3.60s | `Hit_Light` / `Hit` | 轻/重 |
| `AM_Death_Boris` | 2.00s | `SFX_Boris_Death` | |

Cue 槽位：`GC_HitReact_Boris.HitSound` → `SFX_Boris_Hit`；
`GC_Combat_Dead_Enemy_Area1_Boss.DeathSound` → `SFX_Boris_Death`；
`GC_Combat_Knockdown_Enemy_Area1_Boss.KnockdownSound` → `SFX_Boris_Knockdown`。

---

## 四、Crunch（Area2_Crunch 组，12 条）

| 蒙太奇 | 时长 | 音效 |
|---|---|---|
| `Ability_Combo_01_Montage` | 0.93s | `SFX_Crunch_Punch_01` |
| `Ability_Combo_02_Montage` | 0.93s | `SFX_Crunch_Punch_02` |
| `Ability_Combo_03_Montage` | 0.93s | `SFX_Crunch_Punch_03` |
| `AM_HeavyATK` | 1.20s | `SFX_Crunch_GutPunch` |
| `AM_UpperrATk` | 2.00s | `SFX_Crunch_Uppercut` |
| `AM_RangeATK` | 2.00s | `SFX_Crunch_Hook` |
| `AM_Dashing` | 2.71s | `SFX_Crunch_Dash` |
| `AM_Death` | 1.67s | `SFX_Crunch_Death` |
| `AM_HitReact` | 4.27s | `SFX_Crunch_Hit` |

Cue：`GC_HitReact_Crunch.HitSound` / `GC_Combat_Dead_Crunch.DeathSound` /
`GC_Combat_Knockdown_Enemy_Area2_Boss.KnockdownSound`。

Crunch 的拳击音里叠了金属泛音（`metal=1.0`），这是机械体设定，和 Boris 的纯肉体闷响区分开。

---

## 五、Wraith（Area2_Wraith 组，10 条）

| 蒙太奇 | 时长 | 音效 |
|---|---|---|
| `AM_Primary` | 0.90s | `SFX_Wraith_Fire_01` |
| `AM_Primary_Fast` | 0.90s | `SFX_Wraith_Fire_02` |
| `AM_HeavyPrimary` | 1.50s | `SFX_Wraith_Fire_Heavy` |
| `AM_Middle_Explore` | 2.00s | `SFX_Wraith_Explore_Middle` |
| `AM_RemoteExplore` | 2.80s | `SFX_Wraith_Explore_Remote` |
| `AM_Protect` | 1.63s | `SFX_Wraith_Protect` |
| `AM_PrimaryProtect` | 0.97s | `SFX_Wraith_Protect` |
| `AM_Death` | 2.33s | `SFX_Wraith_Death` |
| `AM_Hitreact` | 3.73s | `SFX_Wraith_Hit` |

额外：`SFX_Wraith_Teleport`（目前无蒙太奇使用，留给传送/位移演出）。

---

## 六、通用 / 弹体 / 世界（Common 组，12 条）

| 接入点 | 属性 | 音效 |
|---|---|---|
| `BP_EnemyProjectile_Normal` | `MuzzleSound` | `SFX_Energy_Muzzle_01` |
| `BP_EnemyProjectile_Heavy` | `MuzzleSound` | `SFX_Energy_Muzzle_02` |
| `BP_EnemyProjectile_*` | `HitImpactSound` | `SFX_Energy_Hit_01` |
| `BP_EnemyProjectile_*` | `BlockedImpactSound` | `SFX_Energy_Hit_Wall` |
| `BP_ExploreProjectile_Middle` | `ExplosionSound` | `SFX_Explosion_Medium` |
| `BP_ExploreProjectile_Remote` | `StrikeLaunchSound` | `SFX_Strike_Launch` |
| `BP_ExploreProjectile_*` | `ExplosionSound` | `SFX_Explosion_Small` |
| `BP_Wave` / `BP_Shockwave` | `MuzzleSound` | `SFX_Player_Wave_Cast` |
| 通用敌人 Cue | 各槽位 | `Enemy/Common/*` |

`CRemoteDamageActor` 的分类：
- `MuzzleSound` — `BeginPlay` 全端本地播（无 RPC 开销）
- `HitImpactSound` — `MulticastImpactFX` 命中角色
- `BlockedImpactSound` — 撞墙（为空时回退 HitImpact）

---

## 七、暂未接线（预留给后续）

这些文件已生成但项目里还没有对应的接入点，接新技能时直接用：

- `Common/SFX_Projectile_Whiz` — 弹体擦身而过的多普勒音，需要 `ACRemoteDamageActor`
  每帧算距离触发，属于新功能
- `Common/SFX_Metal_Clang` — 通用金属撞击，可用于格挡/破盾
- `Player/SFX_Player_Swing_Air` — 空中攻击专用挥击
- `Enemy/Area2_Wraith/SFX_Wraith_Teleport` — Wraith 传送
- `Enemy/Common/SFX_Enemy_Melee_Claw_Swipe` — 利爪系敌人

---

## 八、音量设计基准

所有文件按**短时 RMS**定档（不是峰值），所以同样 `target` 值的音效听感等响。
类别基准：

| 类别 | target (dBFS) | 用途 |
|---|---|---|
| `impact` | -11.5 ~ -18 | 命中反馈，最响 |
| `sweep` | -15 ~ -20 | 挥击、空气切割 |
| `sustain` | -10 ~ -21 | 持续/渐变型 |
| `loop` | -19 | 循环底噪，要能长期听 |
| `fast` | -15 ~ -19 | UI/提示类短音 |

Boss 比普通敌人整体高 1.5–3 dB（体型与威胁感），Boris 最低频、Wraith 最亮。

要整体调音量，改 `gen_sfx.py` 里对应行的 target 值重跑即可，`_manifest.csv` 会同步更新。
