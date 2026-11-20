# 音效接入任务书（交接给其他模型 / computer-use）

> 目标：把 `GeneratedSFX/` 里 85 个 WAV 接入 ActionDemo，让战斗有声音。
> 本文件是**唯一权威清单**，所有路径、属性名、数值都已实测核对。
> 执行者请严格按 F1→F5 顺序做，每阶段有验收标准。

---

## F0 前置状态（已由人类完成，不要重复做）

| 项 | 资产 | 状态 |
|---|---|---|
| SoundMix | `/Game/ActionDemo/Audio/SM_Main` | ✔ 已建 |
| 主音量类 | `/Game/ActionDemo/Audio/SC_Master` | ✔ 已建，根类 |
| BGM 类 | `/Game/ActionDemo/Audio/SC_BGM` | ✔ 已建，parent = SC_Master |
| 音效类 | `/Game/ActionDemo/Audio/SC_SFX` | ✔ 已建，parent = SC_Master |
| `BP_GameInstance` 四个属性 | `MainSoundMix` / `MasterSoundClass` / `BGMSoundClass` / `SFXSoundClass` | ✔ 已接线并读回确认 |

C++ 侧已实现（**不要去改代码**）：[CGameInstance.cpp](Source/ActionDemo/Private/Network/CGameInstance.cpp)
`ApplyAudioVolumes()` 会 `PushSoundMixModifier(SM_Main)` + 对三个 SoundClass 做
`SetSoundMixClassOverride`，`PlayBGM()` 会强制把音频组件归到 `SC_BGM`。
所以**只要 SoundWave 的 SoundClass 挂到 SC_SFX，玩家音量滑条就能控制它**。

### 唯一缺的东西：SoundAttenuation

**MCP 没有创建 `USoundAttenuation` 的工厂接口，必须手工建。**

1. Content Browser 进 `/Game/ActionDemo/Audio/`
2. 右键 → **Sounds** → **Sound Attenuation**
3. 命名 `ATT_Combat3D`
4. 打开后设：
   - `Attenuation (Distance)` → **Inner Radius = 400**
   - **Falloff Distance = 2400**
   - 其余保持默认（`Attenuation Shape = Sphere`，`Distance Algorithm = Linear`）

> 为什么需要：所有 3D 音效（`PlaySoundAtLocation`）不挂 attenuation 会变成
> 全图等音量播放，Boss 在 25 米外打你跟贴脸一样响。

---

## F1 导入 85 个 WAV

### 源文件位置（在项目根目录，**不在 Content 里**）

```
C:\Users\linsh\Documents\Unreal Projects\ActionDemo\GeneratedSFX\
├── Player\          31 个
├── Enemy\
│   ├── Area1_Boris\     11 个
│   ├── Area2_Crunch\    12 个
│   ├── Area2_Wraith\    10 个
│   └── Common\           9 个
├── Common\          12 个
├── _manifest.csv    机器可读清单
├── COVERAGE.md      覆盖矩阵
└── _contact_sheet.png
```

### 导入步骤

**目标目录：`/Game/ActionDemo/Audio/SFX/`**（新建，保持 `Audio/` 下只有混音资产）

**computer-use 路线（推荐，最稳）**
1. 在 Content Browser 里进 `/Game/ActionDemo/Audio/`，右键 → New Folder → 命名 `SFX`
2. 打开 Windows 资源管理器，地址栏粘贴：`C:\Users\linsh\Documents\Unreal Projects\ActionDemo\GeneratedSFX`
3. 选中 `Player`、`Enemy`、`Common` **三个文件夹**（不要选那 3 个散文件）
4. 拖进 Content Browser 的 `SFX` 文件夹
5. 弹出 **Import** 对话框：
   - `Import As` = **Audio**（通常自动识别）
   - 勾选 `Auto Create Cue` = **不勾**（我们直接用 SoundWave）
   - 点 **Import All**
6. 等进度条走完（85 个文件，约 1–2 分钟）

**MCP 路线（如果可用）**
MCP 的 `AssetTools.write_file` 只能写**文本**，不能写二进制 WAV，
所以 **MCP 无法导入音频**，必须用上面的人工/computer-use 路线。

### 导入后必做的两个设置

**① 循环音（只有 1 个）**
`/Game/ActionDemo/Audio/SFX/Player/SFX_Player_Charge_Loop`
→ 打开 → 勾 **Looping**。其余 84 个**都不要勾**。

**② 全部 85 个挂 SoundClass**
选中全部 85 个 SoundWave → 右键 → **Asset Actions** → **Bulk Edit via Property Matrix**
→ 找到 `Sound Class` 列 → 全部设为 **`SC_SFX`** → 应用。
（这是让 `SC_SFX` 音量滑条生效的唯一途径，逐个数也行，共 85 次）

### 验收标准

- Content Browser 里 `SFX/Player` 下有 31 个 SoundWave 资产
- 随便点开一个，`Duration` 显示非 0（例：`SFX_Player_Charge_Loop` 显示 ≈1.11 秒）
- 拖一个进关卡按 Play 能听到声音

---

## F2 填 Cue 槽位（零代码，风险最低，先做这个）

### ⚡ 用现成脚本生成全部 payload（强烈推荐）

```bash
python Tools/SFX/emit_payloads.py cue    # 19 条 set_properties 请求
python Tools/SFX/emit_payloads.py bp     # 17 条 set_properties 请求
python Tools/SFX/emit_payloads.py check  # 核对引用的 wav 是否都存在
```

输出每条都是**可直接 POST 到 MCP 的完整 JSON**，`values` 已按
"内嵌转义字符串" 正确编码（手写极易踩坑）。复制 → curl → `get_properties` 读回
→ `save_assets`，三步一条。

**全部 19 个 Cue 资产，每个都有 `USoundBase` 属性，默认都是 `None`。**
这些属性在 C++ 里已声明（[CGC_BaseHitReact.h](Source/ActionDemo/Public/AbilitySystem/GameplayCue/CGC_BaseHitReact.h) 等），
**遵守项目铁律：只在蓝图 CDO 里填，绝不改 C++ 构造函数**。

### 属性名对照（已实测可读写）

| 属性名 | 所属类 |
|---|---|
| `hitSound` | `CGC_BaseHitReact`（及其子类 GC_HitReact_*）|
| `deathSound` | `CGC_Death` |
| `knockdownSound` | `CGC_Knockdown` |
| `knockupSound` | `CGC_Knockup` |
| `reviveSound` | `CGC_Revive` |
| `healSound` | `CGC_DrinkPotion` |
| `perfectDodgeSound` | `CPerfectDodge` |
| `switchSound` | `CGC_WeaponSwitchMode` |
| `enrageSound` | `CGC_PartnerEnrage` |

### 填写表（全部 19 个）

| # | Cue 资产 | 属性 | 填入音效 |
|---|---|---|---|
| 1 | `Player/GC_Combat_HitReact` | `hitSound` | `Player/SFX_Player_Hit_Light_01` |
| 2 | `Player/GC_Death` | `deathSound` | `Player/SFX_Player_Death` |
| 3 | `Player/GC_Combat_Knockdown_Player` | `knockdownSound` | `Player/SFX_Player_Knockdown` |
| 4 | `Player/GC_Combat_Knockup_Player` | `knockupSound` | `Player/SFX_Player_Knockup` |
| 5 | `Player/GC_Combat_Revive` | `reviveSound` | `Player/SFX_Player_Revive` |
| 6 | `Player/GC_Combat_DrinkPotion` | `healSound` | `Player/SFX_Player_Drink` |
| 7 | `Player/GC_PerfectDodge` | `perfectDodgeSound` | `Player/SFX_Player_PerfectDodge` |
| 8 | `Player/GC_WeaponSwitchMode` | `switchSound` | `Player/SFX_Player_WeaponSwitch_Blue` |
| 9 | `Enemy/Area1/GC_HitReact_Boris` | `hitSound` | `Enemy/Area1_Boris/SFX_Boris_Hit` |
| 10 | `Enemy/Area2/GC_HitReact_Crunch` | `hitSound` | `Enemy/Area2_Crunch/SFX_Crunch_Hit` |
| 11 | `Enemy/Area2/GC_HitReact_Wraith` | `hitSound` | `Enemy/Area2_Wraith/SFX_Wraith_Hit` |
| 12 | `Enemy/GC_HitReact_NormalEnemy` | `hitSound` | `Enemy/Common/SFX_Enemy_Hit_Light` |
| 13 | `Enemy/Area1/GC_Combat_Dead_Enemy_Area1_Boss` | `deathSound` | `Enemy/Area1_Boris/SFX_Boris_Death` |
| 14 | `Enemy/Area2/GC_Combat_Dead_Crunch` | `deathSound` | `Enemy/Area2_Crunch/SFX_Crunch_Death` |
| 15 | `Enemy/Area2/GC_Combat_Dead_Wraith` | `deathSound` | `Enemy/Area2_Wraith/SFX_Wraith_Death` |
| 16 | `Enemy/GC_Combat_Dead_Enemy` | `deathSound` | `Enemy/Common/SFX_Enemy_Death` |
| 17 | `Enemy/Area1/GC_Combat_Knockdown_Enemy_Area1_Boss` | `knockdownSound` | `Enemy/Area1_Boris/SFX_Boris_Knockdown` |
| 18 | `Enemy/Area2/GC_Combat_Knockdown_Enemy_Area2_Boss` | `knockdownSound` | ⚠ 见下方说明 |
| 19 | `Enemy/GC_Combat_Knockdown_Enemy` | `knockdownSound` | `Enemy/Common/SFX_Enemy_Knockdown` |

**⚠ #18 注意事项**：`GC_Combat_Knockdown_Enemy_Area2_Boss` 是 Crunch 和 Wraith
**共用**的一张 Cue（两者都路由到这里）。选 `SFX_Crunch_Knockdown` 或
`SFX_Wraith_Knockdown` 都会有一个角色用错音色。建议先填 `SFX_Crunch_Knockdown`，
若之后分家再拆成两张 Cue。

### 填法（两种，任选）

**A. 编辑器手工（computer-use）**
1. 打开 Cue 蓝图（如 `GC_Combat_HitReact`）
2. 顶部 **Class Defaults** 按钮
3. Details 面板搜 `Sound`
4. 在 `Hit Sound` 属性右端点下拉 → 搜索 `SFX_Player_Hit_Light_01` → 选中
5. **Compile** → **Save**

**B. MCP（可批量）**
CDO 路径格式：`/Game/.../GC_名字.Default__GC_名字_C`
（不是 `.GC_名字_C`，那是类本身，读属性会失败）

```
ObjectTools.set_properties
  instance: {refPath: ".../GC_Combat_HitReact.Default__GC_Combat_HitReact_C"}
  values:   '{"hitSound":"/Game/ActionDemo/Audio/SFX/Player/SFX_Player_Hit_Light_01.SFX_Player_Hit_Light_01"}'
```
**`values` 必须是 JSON 字符串（内嵌转义），不能直接传对象**，否则静默返回 false。
写完必须 `get_properties` 读回验证，再 `AssetTools.save_assets` 保存。

### 验收标准

- 19 个 Cue 的对应属性都非 `None`
- 进 PIE，让角色被打一下 → 听到受击音
- 杀死一个敌人 → 听到死亡音

---

## F3 填弹体 / 判定物 BP（也是纯属性）

这些是 `ACRemoteDamageActor` 及其子类，**播放逻辑已在 C++ 里接好**：
- `MuzzleSound` — `BeginPlay` 全端播（发射瞬间）
- `HitImpactSound` — `MulticastImpactFX` 命中角色
- `BlockedImpactSound` — 撞墙（留空则回退 `HitImpactSound`）
- `ExplosionSound` — `ACExplosiveProjectile` 引爆
- `StrikeLaunchSound` — `ACWaitStrikeProjectile` 起飞

### 填写表（属性名均已逐个 list_properties 实测确认）

| BP 资产 | 父类 | 属性 | 音效 |
|---|---|---|---|
| `Gameobject/BP_EnemyProjectile_Normal` | `ACProjectile` | `muzzleSound` | `Common/SFX_Energy_Muzzle_01` |
| 同上 | | `hitImpactSound` | `Common/SFX_Energy_Hit_01` |
| 同上 | | `blockedImpactSound` | `Common/SFX_Energy_Hit_Wall` |
| `Gameobject/BP_EnemyProjectile_Heavy` | `ACProjectile` | `muzzleSound` | `Common/SFX_Energy_Muzzle_02` |
| 同上 | | `hitImpactSound` | `Common/SFX_Energy_Hit_02` |
| 同上 | | `blockedImpactSound` | `Common/SFX_Energy_Hit_Wall` |
| `Gameobject/BP_EnemyProjectile_Fast` | `ACProjectile` | `muzzleSound` | `Enemy/Area2_Wraith/SFX_Wraith_Fire_02` |
| 同上 | | `hitImpactSound` | `Common/SFX_Energy_Hit_02` |
| `Gameobject/BP_ExploreProjectile_Middle` | `ACExplosiveProjectile` | `explosionSound` | `Common/SFX_Explosion_Medium` |
| 同上 | | `muzzleSound` | `Common/SFX_Energy_Muzzle_02` |
| `Gameobject/BP_ExploreProjectile_Remote` | `ACWaitStrikeProjectile` | `strikeLaunchSound` | `Common/SFX_Strike_Launch` |
| 同上 | | `explosionSound` | `Common/SFX_Explosion_Small` |
| `Gameobject/BP_Wave` | `ACSwrdWaveActor` | `muzzleSound` | `Player/SFX_Player_Wave_Cast` |
| `Gameobject/BP_Shockwave` | `ACShockwaveActor` | **`waveSound`** | `Player/SFX_Player_Shockwave` |
| `Gameobject/BP_RemoteATKWave` | `ACConeWaveActor` | `muzzleSound` | `Enemy/Area1_Boris/SFX_Boris_Roar_Cone` |
| `Gameobject/BP_BorisSlamImpact` | `ACExplosiveProjectile` | `explosionSound` | `Enemy/Area1_Boris/SFX_Boris_Slam` |
| 同上 | | `muzzleSound` | `Enemy/Area1_Boris/SFX_Boris_Slam` |

**属性可用性实测结果**（避免填错）：

| BP | 有 `waveSound` | 有 `muzzleSound`/`hitImpactSound`/`blockedImpactSound` | 有 `explosionSound` | 有 `strikeLaunchSound` |
|---|---|---|---|---|
| `BP_Shockwave` | ✔ | ✘ | ✘ | ✘ |
| `BP_BorisSlamImpact` | ✘ | ✔ | ✔ | ✘ |
| `BP_ExploreProjectile_Remote` | ✘ | ✔ | ✔ | ✔ |
| `BP_ExploreProjectile_Middle` | ✘ | ✔ | ✔ | ✘ |
| `BP_Wave` | ✘ | ✔ | ✘ | ✘ |

### 验收标准

- 进 PIE 让 Wraith 射一发 → 听到发射音 + 命中音
- 对墙射一发 → 听到撞墙音（不是命中音）
- 玩家放剑气 → 听到出招音

---

## F4 给蒙太奇挂 Notify（工作量最大，建议分批）

Cue 和 BP 都填完后，招式本身还没声音。攻击音要靠蒙太奇上的
`AnimNotify_PlaySound`（**不能用 `AnimNotify_PlayNiagaraEffect`，那是特效**）。

### 关键前提

**`AnimNotify_PlaySound` 的 `Sound` 属性必须填 SoundWave/SoundCue，
`Volume Multiplier` 建议 1.0（我们的音效已按 RMS 定档，不需要再压）。**

### 55 个蒙太奇 → 音效对照（只列有音效的）

#### 玩家近战（12 个三连段）

| 蒙太奇 | 音效 |
|---|---|
| `Player/Attack/NormalAttack/A/Combo_Attack_01_01_Seq_Montage` | `SFX_Player_Swing_Light_01` |
| `A/..._01_02_Seq_Montage` | `SFX_Player_Swing_Light_02` |
| `A/..._01_03_Seq_Montage` | `SFX_Player_Swing_Light_03` |
| `A/..._01_04_Seq_Montage` | `SFX_Player_Swing_Light_04` |
| `B/Combo_Attack_02_01_Seq_Montage` | `SFX_Player_Swing_Light_01` |
| `B/..._02_02_Seq_Montage` | `SFX_Player_Swing_Light_02` |
| `B/..._02_03_Seq_Montage` | `SFX_Player_Swing_Light_03` |
| `B/..._02_04_Seq_Montage` | `SFX_Player_Swing_Light_04` |
| `C/Combo_Attack_03_01_Seq_Montage` | `SFX_Player_Swing_Heavy_01` |
| `C/..._03_02_Seq_Montage` | `SFX_Player_Swing_Light_02` |
| `C/..._03_03_Seq_Montage` | `SFX_Player_Swing_Heavy_01` |
| `C/..._03_04_Seq_Montage` | `SFX_Player_Swing_Heavy_02` |

放在**挥击判定帧**（通常是 `ANS_AttackTraceWindow_Player` 起点，或挥武器最快的那一帧）。

#### 玩家技能 / 反应（12 个）

| 蒙太奇 | 音效 | Notify 位置 |
|---|---|---|
| `Attack/Run_Attack_01_Seq_Montage` | `SFX_Player_Swing_Heavy_01` | 挥击帧 |
| `Attack/AM_Attack_Air_To_Floor` | `SFX_Player_Swing_Air` | 下砸起手；落地帧再挂 `SFX_Player_Impact_Blunt` |
| `Attack/AM_Combo_Attack_Wave` | `SFX_Player_Wave_Cast` | 剑气射出帧 |
| `Attack/AM_HeavyAttack` | `SFX_Player_Swing_Heavy_02` | 松手挥出帧；震波帧再挂 `SFX_Player_Shockwave` |
| `Dodge/AM_Dodge_Combat` | `SFX_Player_Dodge` | 翻滚起手 |
| `Dodge/AM_PerfectDodge_Combat` | `SFX_Player_PerfectDodge` | 触发瞬间 |
| `AM_DrinkPotion1` | `SFX_Player_Drink` | 吞咽帧 |
| `HitReact/AM_Hit_Combat` | `SFX_Player_Hit_Light_01` | 受击起始 |
| `HitReact/AM_Hit_Combat_Air` | `SFX_Player_Hit_Light_02` | 受击起始 |
| `HitReact/AM_Hit_Large` | `SFX_Player_Hit_Heavy` | 受击起始 |
| `KnockDown/AM_KnockDown` | `SFX_Player_Knockdown` | 倒地瞬间 |
| `AM_Get_Up` | `SFX_Player_GetUp` | 起身起始 |

#### 玩家死亡（3 个）

| 蒙太奇 | 音效 |
|---|---|
| `Death/AM_Hit_Death` | `SFX_Player_Death` |
| `Death/AM_Large_Death` | `SFX_Player_Death_Large` |
| `Death/AM_KnockDownDeath` | `SFX_Player_Death_Knockdown` |

> **注意**：玩家死亡音在 `GC_Death.deathSound` 已经填了（F2），
> **两者会重复播**。二选一：要么删掉这里的 Notify，要么把 GC 的留空。
> 建议**只留 GC**（因为 GC 走伤害库全端一致），蒙太奇上不加。

#### Boris（9 个）

| 蒙太奇 | 音效 |
|---|---|
| `Enemy/Area1/Boss/GB_Primary_A_Montage` | `SFX_Boris_Swing_01` |
| `GB_Primary_B_Montage` | `SFX_Boris_Swing_02` |
| `AM_DistantATK_P1` | `SFX_Boris_Swing_01` |
| `AM_DistantATK_P2` | `SFX_Boris_Swing_02` |
| `AM_SecondaryAbility` | `SFX_Boris_Slam` |
| `AM_RemoteATK` | `SFX_Boris_Roar_Cone` |
| `AM_Warning` | `SFX_Boris_Warning` |
| `AM_HitReact_Boris` | ⚠ 已在 `GC_HitReact_Boris` 填了，不要重复 |
| `AM_Death_Boris` | ⚠ 已在 `GC_Combat_Dead_Enemy_Area1_Boss` 填了，不要重复 |

#### Crunch（8 个）

| 蒙太奇 | 音效 |
|---|---|
| `Area2/Boss_Melee/Ability_Combo_01_Montage` | `SFX_Crunch_Punch_01` |
| `Ability_Combo_02_Montage` | `SFX_Crunch_Punch_02` |
| `Ability_Combo_03_Montage` | `SFX_Crunch_Punch_03` |
| `AM_HeavyATK` | `SFX_Crunch_GutPunch` |
| `AM_UpperrATk` | `SFX_Crunch_Uppercut` |
| `AM_RangeATK` | `SFX_Crunch_Hook` |
| `AM_Dashing` | `SFX_Crunch_Dash` |
| `AM_HitReact` / `AM_Death` | ⚠ 已在 GC 填了，不要重复 |

#### Wraith（7 个）

| 蒙太奇 | 音效 |
|---|---|
| `Area2/Boss_Range/AM_Primary` | `SFX_Wraith_Fire_01` |
| `AM_Primary_Fast` | `SFX_Wraith_Fire_02` |
| `AM_HeavyPrimary` | `SFX_Wraith_Fire_Heavy` |
| `AM_Middle_Explore` | `SFX_Wraith_Explore_Middle` |
| `AM_RemoteExplore` | `SFX_Wraith_Explore_Remote` |
| `AM_Protect` | `SFX_Wraith_Protect` |
| `AM_PrimaryProtect` | `SFX_Wraith_Protect` |
| `AM_Hitreact` / `AM_Death` | ⚠ 已在 GC 填了，不要重复 |

### Notify 挂法

**A. computer-use 手工（53 个蒙太奇，慢但可靠）**
1. 双击蒙太奇打开 Persona
2. 底部 Notify 轨道右键 → **Add Notify** → 搜 `PlaySound`
3. 拖到目标帧（如挥击判定帧）
4. 选中该 Notify → Details 面板 `Sound` 填对应 SoundWave
5. **Apply** → **Save**

**B. Python 脚本（快，但要 UE Python 环境）**
项目 AGENTS.md 记录过可行路径：控制台执行 `py "脚本.py"`，
用 `unreal.AnimationLibrary` 的 `add_animation_notify_event`。
⚠ 这条路需要 `AnimNotify_PlaySound` 的 **实例**，而 `add_animation_notify_event`
签名对带属性的 Notify 支持不稳定，**建议先用 3 个蒙太奇试通再批量**。

### 验收标准

- 玩家普攻 4 连 → 每刀都有挥击声
- Boris 挥拳 → 有沉重挥击声
- Wraith 射 3 连发 → 每发都有发射声

---

## F5 BGM（可选，需要音乐素材）

`BP_GameInstance` 有 5 个 BGM 槽位，**目前全是空**，且项目里**没有任何音乐素材**
（`GeneratedSFX` 也没做 BGM——生成器只做音效）。

| 属性 | 触发时机 |
|---|---|
| `MainMenuBGM` | 进主菜单 |
| `ExplorationBGM` | 探索 / 等待开战 |
| `CombatBGM` | `InProgress` 阶段 |
| `VictoryBGM` | 胜利结算 |
| `DefeatBGM` | 失败结算 |

要填的话自己找音乐素材，或让我扩展生成器做程序化背景音乐（当前没做）。
**不填不影响游戏运行，只是没音乐。**

---

## 常见坑（已踩过的，别再踩）

| 坑 | 症状 | 正确做法 |
|---|---|---|
| **CDO 路径写错** | `get_properties` 报 "could not be read" | 用 `.Default__XX_C`，不是 `.XX_C` |
| **set_properties 传对象** | 静默返回 false，属性没变 | `values` 传 **JSON 字符串**，写完读回 |
| **PIE 期间改资产** | 报 `InterchangeEditorScriptLibrary` 错误 | 先停 PIE |
| **在 C++ ctor 里写默认值** | Live Coding 后蓝图 CDO 拿不到 | 只改蓝图资产（项目铁律）|
| **音效没挂 SoundClass** | 音量滑条无效 | 85 个全部设 `SC_SFX` |
| **3D 音效没挂 Attenuation** | 全图等响 | 全部设 `ATT_Combat3D` |
| **循环音没勾 Looping** | `Charge_Loop` 只播一遍 | 只给这一个勾 |
| **GC 和蒙太奇重复填** | 一个受击响两次 | 受击/死亡只留 GC 侧 |
| **`bStopAllMontages`** | 攻击被受击打断（历史机制，别动） | 见 AGENTS.md 受击打断章节 |

---

## 建议执行顺序与工作量

| 阶段 | 内容 | 数量 | 预估 | 风险 |
|---|---|---|---|---|
| F0 | 建 `ATT_Combat3D` | 1 | 2 分钟 | 无 |
| F1 | 导入 85 个 WAV + 挂 SoundClass | 85 | 15 分钟 | 低 |
| F2 | 填 19 个 Cue 槽位 | 19 | 30 分钟 | **低（先做这个）** |
| F3 | 填 15 个 BP 属性 | 15 | 20 分钟 | 低 |
| F4 | 挂 53 个蒙太奇 Notify | 53 | 2–3 小时 | 中 |
| F5 | BGM | 5 | 取决于素材 | 低 |

**强烈建议 F0→F1→F2→F3 一次做完**，那时游戏已经"有声音"了（受击、死亡、
破韧、弹体、爆炸全覆盖），可以立刻验证音量和混音是否正确。
F4 的蒙太奇 Notify 最后做，可以按区域分批（先 Boris 一个区试水）。

---

## 给执行模型的约束

1. **不要改 C++ 代码**。所有槽位都是现有 `UPROPERTY`，填资产即可。
2. **不要动 `GeneratedSFX/` 里的 WAV**。要调音就改 `Tools/SFX/gen_sfx.py` 重跑。
3. **每写完一批必须 `get_properties` 读回 + `save_assets` 保存**。
4. **改之前先 `list_properties` 确认属性名存在**，不存在就跳过并报告。
5. 遇到 `isError: true` 先看错误文本，通常是路径或类型问题，不要盲目重试。
6. F4 期间若要批量改蒙太奇，**每 5 个存一次档**，避免一次崩掉全丢。
