# Boss 行为树设计文档（BT v1 搭建规格 + 面向系统 + 多人仇恨）

> 2026-11-07 讨论定稿。本档是**编辑器手工搭建规格**——BT 图编辑超出 MCP 能力，全部条目按此照搭；
> 搭建完成后可回 MCP（ObjectTools）核对资产引用与 CDO 配置。
> v1 原则：纯优先级 + 距离窗口 + 冷却；血量阶段制/加权随机留 v2，本轮不做。

---

## 0. 范围与现状

**覆盖**：Boris（Area1 全距离混合）、Crunch（Area2 近战压制）、Wraith（Area2 远程压制）三棵独立树
+ 全 Boss 通用的面向系统（§6）。

**本轮不做**（明确出界）：
- Wraith 五发弹体接线（WraithOrb 五件套预置未接线，GA 激活后可能零弹体——已知风险，另行处理）；
- Boss 攻击蒙太奇摆 Interruptible Window（独立待办，全项目当前零命中 = 全部招式全程伪霸体）；
- 血量阶段制、招式加权随机（v2）；
- GA 侧任何重构（连段在 BT 层表达，不动 GA）。

**已就绪的代码积木**（BT 只管摆，不需要新 C++）：

| 积木 | 类/资产 | 作用 |
|---|---|---|
| 目标数据 | `UCBTService_UpdateTargetInfo` | 写黑板三键（Actor/距离/位置）；威胁档→感知档→最近玩家兜底；服务默认 0.5s |
| 横移落点 | `UCBTService_FindStrafePos` | 以目标为圆心等距环绕弧点写 `MoveToPos`（激活即写 + 0.5s 刷） |
| 后撤落点 | `UCBTService_FindBackwardPos` | 沿远离方向推进写 `MoveToPos`（持续拉开） |
| 横移方向 | `UCBTTask_RandomStrafeDirection` | 随机写 `StrafeLeft` 布尔键 |
| 出招 | `BTT_Attack`（蓝图任务，复用 NormalEnemy 那个资产，**勿新建**） | 按数组 tag 激活 GA 并等 `Attacking` 结束；Boss 用法 = **数组只放一个 tag** |
| 冷却 | 引擎 `BTDecorator_Cooldown` | 每节点独立 |
| 距离门控 | 引擎黑板算术装饰器 | 对 `TargetDistance`（Float，cm）做 Less/Greater 比较 |
| 目标门控 | 引擎黑板 Is Set 装饰器 | `TargetActor` 有值才出招 |
| 防饿死 | 引擎 `BTDecorator_TimeLimit` | 走位分支限时强制重评估 |

**本轮需要的新 C++**（面向系统四笔，详见 §6）：UpdateRotationMode 敌人分支、UpdateTargetInfo 的
SetFocus/ClearFocus、`UBTDecorator_AngleToTarget` 角度门、`bLockFacingDuringAttack` 近战锁向。

**资产现状**（2026-11-07 实测）：GA 的 AbilityTags 已全部配好区域招式 tag（Boris 6/6、Crunch 7/7、
Wraith 7/7），BTT_Attack 可直接按 tag 点名。`BB_Boris` / `AIC_BorisBossController` / `BT_BorisBoss`
空壳资产已建，Area2 双 Boss 的 BB/AIC/BT 全缺。三个 Boss CDO 已核（伪霸体开、cue 标签齐、威胁组件
5s/1.2/3s 就位）。Area2 两张受击蒙太奇槽位已改 UpperBody。

**免巡逻**：Boss 走 AwaitBattle 冻结（`Brain->StopLogic`），开战 `StartCombat` 才恢复——**三棵树都是
纯战斗树**，不要普通敌人那套巡逻/leash 分支。

---

## 1. 通用骨架：两段式（出招优先级链 + 走位兜底层）

三棵树同构：

```
ROOT
 └ Selector                                ← 根选择器
    │ [Service: UpdateTargetInfo]          ← 挂根上，0.5s，键绑 TargetActor/TargetDistance/TargetLocation
    ├ [!IsSet TargetActor] Wait 0.5        ← 目标丢失兜底（理论上走不到：Boss 恒有最近玩家兜底）
    ├ Selector「出招层」                    ← 每招一分支，优先级从上到下（详见各 Boss 节）
    └ Selector「走位层」                    ← 冷却空窗期的行动填充，最低优先级
```

两条设计基线：

1. **出招永远优先于走位**——手感基准。走位层只在全部招式 CD/窗口不满足时兜底，让 Boss 冷却空窗
   也在动，不站桩。
2. **攻击分支不需要 Observer Aborts 管播放**——BTT_Attack 是原子任务（播完蒙太奇自然返回），
   播放中玩家跑掉由 GA 自身兜底（突进有命中/距离/落地退出、弹体发射后自寻的），树上不中断攻击。
   攻击的中断只来自伤害库（受击/打断/死亡），与 BT 无关。

### 1.1 装饰器中止策略（最容易搭错的部分，逐分支照抄）

| 分支类型 | 装饰器 | Observer Aborts | 理由 |
|---|---|---|---|
| 攻击分支 | Is Set（TargetActor） | **Lower Priority** | 目标出现/丢失时踢掉正在跑的走位 |
| 攻击分支 | 窗口算术装饰器（双边窗口 = 两条） | **Lower Priority** | 玩家走进窗口 + CD 好时，距离键变化即刻踢走位抢出招（响应性） |
| 攻击分支 | 角度门 `AngleToTarget ≤ 阈值` | **Lower Priority** | 转身到位即刻放行出招；背对时该招不亮（面向系统 §6） |
| 攻击分支 | Cooldown | None | 时间驱动，无观察语义 |
| 攻击分支（运行中） | （无 Self 中止） | — | 播放中不自杀：出招不打断是基线，中断走伤害库 |
| 连段分支（可选加强） | 同窗口再挂一份 | **Self** | 玩家翻滚出贴身窗 → 连段自断（闪避奖励），见 §5 |
| 走位·环绕 | 进带装饰器（≤ 进阈值） | **None** | 只管进，不许踢别人 |
| 走位·环绕 | 守带装饰器（≤ 退阈值） | **Self** | 距离越出退阈值 → 分支自杀重评估（滞回的"迟出"侧） |
| 走位·逼近 | > 阈值（单条） | **None** | 只管进；MoveTo 到 accept 半径自然完成 |
| 全部走位分支 | Time Limit 2s（逼近 3s） | — | **防饿死**：走位是持续任务不会自己结束，限时强制重评估，出招延迟上界 = 段长 |

**滞回带原理**（环绕分支为例，进 600 / 退 750）：
两条同向装饰器 `TargetDistance ≤ 600`（Aborts=None）+ `TargetDistance ≤ 750`（Aborts=Self）——
进带须 ≤600；运行中缓冲到 750 才自杀退出；退出后须重新 ≤600 才再进。
两条阈值间（600~750）不会来回抖。

**为什么 CD 好了走位不会永久霸占**：Cooldown 完成不触发黑板观察中止——走位分支靠 Time Limit 2s
到期强制树体重评估，此刻 CD 已好 → 出招层命中。**出招延迟上界 = Time Limit 段长**，这是本骨架的
核心保险丝。

### 1.2 攻击分支模板（每招照抄）

```
Sequence
 ├ [IsSet TargetActor, LP] [窗口算术装饰器(可两条), LP] [AngleToTarget ≤ 阈值, LP] [Cooldown Xs, None]   ← 挂在 Sequence 上
 ├ BTT_Attack（tag 数组 = 该招单元素）
 └ Wait（WaitTime 0.35, RandomDeviation 0.15）    ← 呼吸感 0.2~0.5s 随机
```

呼吸节点是**独立 Wait**（讨论定稿）：招式动画时长与出招间隔解耦，调节奏只动 Wait/CD 两个数，
互不牵连。连段内子步间隔用固定 0.2s（见 §5），不走随机。

### 1.3 走位分支模板

```
环绕（贴身/远距通用）：
Sequence
 ├ [≤ 进阈值, None] [≤ 退阈值, Self] [Time Limit 2s]        ← 挂 Sequence
 ├ BTT_RandomStrafeDirection（写 StrafeLeft，瞬间完成）
 └ MoveTo
    ├ MoveToPos（勾 Observe Blackboard Value）
    └ [Service: FindStrafePos 挂本节点]（TargetActor/StrafeLeft/MoveToPos 三键绑定）

逼近：
Sequence
 ├ [> 阈值, None] [Time Limit 3s]
 └ MoveTo TargetActor（Acceptance Radius = 停距）
```

后撤（Wraith 专用）：环绕模板把 FindStrafePos 换 FindBackwardPos（无 StrafeLeft，Task 也去掉），
滞回对方向相反（进带 ≤400 / 守带 <550）。

### 1.4 黑板键表（每 Boss 一张 BB 资产照此建 5 键）

| 键名 | 类型 | 写者 | 读者 |
|---|---|---|---|
| `TargetActor` | Object | UpdateTargetInfo | Is Set 装饰器、FindStrafePos/FindBackwardPos、逼近 MoveTo |
| `TargetDistance` | Float | UpdateTargetInfo | 全部窗口/滞回算术装饰器 |
| `TargetLocation` | Vector | UpdateTargetInfo | 本版未用（预留，逼近绑 Actor 即可） |
| `MoveToPos` | Vector | FindStrafePos / FindBackwardPos | 走位 MoveTo（勾 Observe） |
| `StrafeLeft` | Bool | RandomStrafeDirection | FindStrafePos |

> 代码后续项：`CBTBlackboardKeys.h` 补 `TargetActor`/`TargetDistance`/`TargetLocation` 三个常量
> （MoveToPos/StrafeLeft 已有），C++ 侧引用不落裸字符串。

---

## 2. Boris（Area1·全距离混合）

**人设**：远近都能打，远距有压制技，被拉开会用突进扑回来。

### 出招优先级（初值，全部可调；调手感优先动 CD）

| 优先 | 招式 | tag（数组单元素） | 窗口 (cm) | 角度门 | CD |
|---|---|---|---|---|---|
| 1 | Blast 特殊技 | `Abilities.Enemy.Area1.Boss.Special.Blast` | [0, 1200] | 60° | 20s |
| 2 | RemoteATK 锥波 | `Abilities.Enemy.Area1.Boss.Ranged.RemoteATK` | [800, ∞) | 60° | 8s |
| 3 | P2 跃砸 | `Abilities.Enemy.Area1.Boss.Melee.DistantP2` | [350, 1500] | 45° | 12s |
| 4 | P1 弧扑 | `Abilities.Enemy.Area1.Boss.Melee.DistantP1` | [350, 1500] | 45° | 10s |
| 5 | M02 近战 | `Abilities.Enemy.Area1.Boss.Melee.M02` | [0, 450] | 30° | 6s |
| 6 | M01 近战 | `Abilities.Enemy.Area1.Boss.Melee.M01` | [0, 450] | 30° | 4s |

M01/M02 CD 互错开（4/6）→ 贴身轮换不撞车。P1/P2 同窗不同 CD，突进自然交替。
Blast 走 UCBaseEnemyAttack 直系（非近战根类）→ 攻击期默认跟踪转向，符合锥波朝人推的语义。

### 走位层

| 分支 | 条件 | 行为 |
|---|---|---|
| 逼近 | > 600 | MoveTo TargetActor，Accept 500，TimeLimit 2s |
| 环绕 | 进 ≤600 / 守 ≤750 | FindStrafePos 等距环绕，TimeLimit 2s |

### 树形总图

```
ROOT
 └ Selector [Service: UpdateTargetInfo 0.5s]
    ├ [!IsSet TargetActor] Wait 0.5
    ├ Selector「出招层」
    │   ├ Seq [IsSet LP][≤1200 LP][Angle≤60 LP][CD20]  BTT_Attack(Blast)      → Wait 0.35±0.15
    │   ├ Seq [IsSet LP][≥800 LP][Angle≤60 LP][CD8]    BTT_Attack(RemoteATK)  → Wait
    │   ├ Seq [IsSet LP][≥350 LP][≤1500 LP][Angle≤45 LP][CD12] BTT_Attack(P2) → Wait
    │   ├ Seq [IsSet LP][≥350 LP][≤1500 LP][Angle≤45 LP][CD10] BTT_Attack(P1) → Wait
    │   ├ Seq [IsSet LP][≤450 LP][Angle≤30 LP][CD6]    BTT_Attack(M02)        → Wait
    │   └ Seq [IsSet LP][≤450 LP][Angle≤30 LP][CD4]    BTT_Attack(M01)        → Wait
    └ Selector「走位层」
        ├ Seq [>600 None][TimeLimit 2s]  MoveTo TargetActor accept=500
        └ Seq [≤600 None][≤750 Self][TimeLimit 2s]
            BTT_RandomStrafeDirection → MoveTo MoveToPos(Observe) [Svc: FindStrafePos]
```

---

## 3. Crunch（Area2·近战压制）

**人设**：贴脸连段压制，被拉开唯一解是 Dashing 直线突进；没有远程资本。

### 出招优先级

| 优先 | 招式 | tag | 窗口 | 角度门 | CD |
|---|---|---|---|---|---|
| 1 | Dashing 突进 | `Abilities.Enemy.Area2.Crunch.Dash.Dashing` | [300, 1500] | 45° | 15s |
| 2 | UpperATK 上挑 | `Abilities.Enemy.Area2.Crunch.Melee.UpperATK` | [0, 300] | 30° | 10s |
| 3 | HeavyATK 重击 | `Abilities.Enemy.Area2.Crunch.Melee.HeavyATK` | [0, 300] | 30° | 8s |
| 4 | Combo 三连段 | `Abilities.Enemy.Area2.Crunch.Melee.Combo01/02/03` | [0, 300] | 30° | 整段 9s |
| 5 | RangeATK 近战变招 | `Abilities.Enemy.Area2.Crunch.Ranged.RangeATK` | [0, 300] | 30° | 5s |

Dashing 是唯一拉近手段 → 优先级最高；CD 15s 拉长空窗，空窗由逼近分支填（见走位），
观感 = "突进 → 贴身压制一阵 → 突进 CD 好 → 再突进"。

RangeATK 设计定位是近战压制变招（父类 UCEnemyNormalAttack，不生成弹体），窗口贴身不变。

### 走位层

| 分支 | 条件 | 行为 |
|---|---|---|
| 持续逼近 | > 350 | MoveTo TargetActor，Accept 300，TimeLimit **3s**（逼近比环绕段长，人设是不给你喘息） |
| 环绕 | 进 ≤350 / 守 ≤500 | FindStrafePos，TimeLimit 2s |

### 树形总图

```
ROOT
 └ Selector [Service: UpdateTargetInfo 0.5s]
    ├ [!IsSet TargetActor] Wait 0.5
    ├ Selector「出招层」
    │   ├ Seq [IsSet LP][≥300 LP][≤1500 LP][Angle≤45 LP][CD15] BTT_Attack(Dashing) → Wait
    │   ├ Seq [IsSet LP][≤300 LP][Angle≤30 LP][CD10]  BTT_Attack(UpperATK) → Wait
    │   ├ Seq [IsSet LP][≤300 LP][Angle≤30 LP][CD8]   BTT_Attack(HeavyATK)  → Wait
    │   ├ Seq [IsSet LP][≤300 LP][Angle≤30 LP][≤300 Self(可选)][CD9]
    │   │   BTT_Attack(Combo01) → Wait 0.2 → BTT_Attack(Combo02) → Wait 0.2 → BTT_Attack(Combo03) → Wait
    │   └ Seq [IsSet LP][≤300 LP][Angle≤30 LP][CD5]   BTT_Attack(RangeATK)  → Wait
    └ Selector「走位层」
        ├ Seq [>350 None][TimeLimit 3s]  MoveTo TargetActor accept=300
        └ Seq [≤350 None][≤500 Self][TimeLimit 2s]
            BTT_RandomStrafeDirection → MoveTo MoveToPos(Observe) [Svc: FindStrafePos]
```

连段分支说明见 §5。

---

## 4. Wraith（Area2·远程压制）

**人设**：别让我舒服贴脸——被贴身必后撤拉开 + 反制；远距弹幕轮转压制。

### 出招优先级

| 优先 | 招式 | tag | 窗口 | 角度门 | CD |
|---|---|---|---|---|---|
| 1 | Protect 反制 | `Abilities.Enemy.Area2.Wraith.Melee.Protect` | [0, 400] | 30° | 12s |
| 2 | PrimaryProtect 反制 | `Abilities.Enemy.Area2.Wraith.Melee.PrimaryProtect` | [0, 400] | 30° | 8s |
| 3 | RemoteExplore 悬停锁定 | `Abilities.Enemy.Area2.Wraith.Ranged.RemoteExplore` | [400, 1500] | 75° | 15s |
| 4 | MiddleExplore 定距空爆 | `Abilities.Enemy.Area2.Wraith.Ranged.MiddleExplore` | [600, 1500] | 75° | 12s |
| 5 | HeavyPrimary 重弹 | `Abilities.Enemy.Area2.Wraith.Ranged.HeavyPrimary` | [400, ∞) | 75° | 8s |
| 6 | PrimaryFast 快弹 | `Abilities.Enemy.Area2.Wraith.Ranged.PrimaryFast` | [400, ∞) | 75° | 4s |
| 7 | Primary 常规弹 | `Abilities.Enemy.Area2.Wraith.Ranged.Primary` | [400, ∞) | 75° | 3s |

反制双招排最高：贴身即出，与后撤走位并行成"边退边打"。
Primary/PrimaryFast 低优先高频填充（CD 3/4 互错），保证远距弹幕不空窗。

### 走位层

| 分支 | 条件 | 行为 |
|---|---|---|
| 后撤拉开 | 进 ≤400 / 守 <550 | FindBackwardPos 持续后撤，TimeLimit 2s |
| 远距环绕 | ≥550 | FindStrafePos 等距环绕，TimeLimit 2s |

后撤守带用 `<550`（进 400 / 退 550，带间 400~550 缓冲）；环绕无守带（等距环绕自己不改距离，
玩家压进来落到 ≤400 自然切后撤）。**无逼近分支**——她永远不想离你更近。

### 树形总图

```
ROOT
 └ Selector [Service: UpdateTargetInfo 0.5s]
    ├ [!IsSet TargetActor] Wait 0.5
    ├ Selector「出招层」
    │   ├ Seq [IsSet LP][≤400 LP][Angle≤30 LP][CD12]  BTT_Attack(Protect)        → Wait
    │   ├ Seq [IsSet LP][≤400 LP][Angle≤30 LP][CD8]   BTT_Attack(PrimaryProtect) → Wait
    │   ├ Seq [IsSet LP][≥400 LP][≤1500 LP][Angle≤75 LP][CD15] BTT_Attack(RemoteExplore)  → Wait
    │   ├ Seq [IsSet LP][≥600 LP][≤1500 LP][Angle≤75 LP][CD12] BTT_Attack(MiddleExplore) → Wait
    │   ├ Seq [IsSet LP][≥400 LP][Angle≤75 LP][CD8]   BTT_Attack(HeavyPrimary)   → Wait
    │   ├ Seq [IsSet LP][≥400 LP][Angle≤75 LP][CD4]   BTT_Attack(PrimaryFast)    → Wait
    │   └ Seq [IsSet LP][≥400 LP][Angle≤75 LP][CD3]   BTT_Attack(Primary)        → Wait
    └ Selector「走位层」
        ├ Seq [≤400 None][<550 Self][TimeLimit 2s]
        │   MoveTo MoveToPos(Observe) [Svc: FindBackwardPos]
        └ Seq [≥550 None][TimeLimit 2s]
            BTT_RandomStrafeDirection → MoveTo MoveToPos(Observe) [Svc: FindStrafePos]
```

---

## 5. 连段表达（Crunch Combo01→02→03，讨论定稿：BT Sequence 串行）

```
Seq [窗口装饰器同单招 + 角度门 + 可选 Self 守带 + CD 9s 整段]
   BTT_Attack(Combo01) → Wait 0.2 → BTT_Attack(Combo02) → Wait 0.2 → BTT_Attack(Combo03) → Wait 0.35±0.15
```

- 三个独立 GA 串行，中间固定 Wait 0.2（连段内紧凑不随机）；整段一个 CD，保证连段节奏感。
- 子步间窗口不复查（序列原子性）——除非挂**可选 Self 守带** `≤300, Aborts=Self`：
  玩家翻滚出 300cm → 连段中途自断，"闪避打断连段"作为操作奖励。**默认建议挂上**；
  若实测想保完整连段压迫感，删掉该装饰器即可，其余不动。
- GA 互斥闸（UCBaseEnemyAttack）保证子步不会并行激活，Sequence 顺序天然安全。

---

## 6. 面向系统（全 Boss 通用，本轮新 C++）

> 规则源头：**所有 GA 都需要 Boss 面朝玩家才能触发**；朝向语义 = Boss→玩家**位置向量**
> （瞄"人在哪"），与玩家自身脸朝哪无关。

### 6.1 现状与根因（2026-11-07 代码核实的三个硬事实）

1. 敌人现在 `bOrientRotationToMovement=true`（脸随移动方向）——横移/后撤时可能背对玩家出招；
2. `UpdateRotationMode()` **每帧跑**（挂 `UpdateCharacterStateBeforeMovement`），每帧把朝向写回
   orient=true/desired=false——**BP 里翻勾零代码路线走不通，第一帧就被改写回去**；
3. `SetFocus` 全项目零调用，AI 控制器焦点是干净空地。

### 6.2 三层架构

**第 1 层·持续面向（"转身"本体）——`SetFocus` + DesiredRotation**：
- ① `UpdateRotationMode` 加敌人分支：敌人挂 `bFaceFocusTarget`（`CBaseEnemyCharacter` 开关、
  `CBossEnemy` ctor 开，照 `bAttackHitArmor` 惯例）时 `orient=false / desired=true`；
  放在击飞冻结检查之后、玩家逻辑之前。面锁 tag（第 3 层）存在时再降级 `desired=false`。
- ② `UpdateTargetInfo` 服务：目标有效时 `SetFocus(目标)`；目标无效/死亡时 `ClearFocus`
  （防 Boss 对尸体转）。
- 效果：Boss 全程以 `TurnRotationRate` 平滑转向玩家——横移=侧身环绕、后撤=面对你倒退
  （Wraith 漫画式后撤射击白送）、静止=原地转身。**"先转身再出招"的转身不需要任何转向任务，
  就是这个连续旋转**。
- 转身速度逐 Boss 调：改各 Boss BP 上 CMC 的 `TurnRotationRate`（UPROPERTY 逐 BP 可编辑，
  每帧改写用的正是它，天然存活）——建议 **Boris 400 / Crunch 300 / Wraith 500**。

**第 2 层·出招面向门——新装饰器 `UBTDecorator_AngleToTarget`（~60 行）**：
- 读 `TargetActor` 键**实时**算朝向夹角（Boss 前向 vs 指向玩家位置的向量），阈值逐节点配
  （近战 30~45°、远程 60~75°），挂攻击分支（LP 中止）。
- 为什么不写黑板角度键走引擎算术装饰器：服务 0.5s 间隔的陈旧值扛不住近身绕跑——玩家 600cm/s
  在 300cm 处环绕，方位角速度 ≈114°/s，半秒陈旧=57° 漂移，30° 的门等于没装。装饰器在节点
  评估瞬间现算，无此问题。
- 行为闭环：背对时该招不亮 → 走位层继续（横移本身在转身）→ 转到位，装饰器放行 → 出招。
  **背身期=玩家的输出窗口**。

**第 3 层·攻击期转向语义——近战锁向、远程跟踪（讨论定稿）**：
- `UCBaseEnemyAttack` 加 `bLockFacingDuringAttack`（近战三根类 ctor 置 true，远程默认 false）：
  激活挂 loose tag `Status.AttackFaceLock`、EndAbility 全路径摘除（含打断/死亡）；
  第 1 层读到该 tag → `desired=false`（动画接管朝向）。
- 效果：近战出招即锁向（绕身走位可躲横扫，翻滚收益高，动作游戏惯例）；远程全程追踪
  （弹道不能白送免费侧闪）。
- Boris Blast 走 UCBaseEnemyAttack 直系默认 false = 跟踪，符合锥波朝人推的语义。

**第 4 层·前摇细修（polish，挂账）**：已有 `CRotateCharacter` 蒙太奇通知专为此而生（当前全项目
零引用），摆进攻击蒙太奇前摇段继续转正残余角度。**注意**：其内部 `GetTargetRotate` 只认玩家
（敌人 Cast 直接返回 ZeroRotator）——用到 Boss 蒙太奇前须先加敌人分支（敌人从控制器 Focus 点
取朝向，~10 行）。与 Interruptible Window 同属蒙太奇资产批次，本轮不做。

### 6.3 朝向语义表（钉死）

| 层 | 朝向目标 | 玩家自身朝向参与？ |
|---|---|---|
| 持续面向（Focus+DesiredRotation） | 玩家**位置** | 否 |
| 出招角度门（AngleToTarget 装饰器） | Boss前向 vs **指向玩家位置的向量**夹角 | 否 |
| 攻击期跟踪（远程） | 玩家**位置** | 否 |
| 近战锁向 | 出招瞬间玩家**位置** | 否 |

已知影响（知情决策）：Boss 全程面向玩家 → **绕背打法永久失效**，躲招剩拉距离/翻滚 i 帧
（coop 合理，单人难度上升）；带 root motion 蒙太奇播放期旋转由动画接管，播完恢复追踪。

### 6.4 C++ 工作量清单（四笔）

| # | 改动 | 位置 | 量级 |
|---|---|---|---|
| 1 | `bFaceFocusTarget` 开关 + 敌人分支（击飞检查后、玩家逻辑前；面锁 tag 存在时降级） | `CBaseEnemyCharacter` / `CBossEnemy` ctor / `UpdateRotationMode` | ~15 行 |
| 2 | 目标有效 `SetFocus` / 无效+死亡 `ClearFocus` | `UpdateTargetInfo` 服务 | ~6 行 |
| 3 | `UBTDecorator_AngleToTarget`：实时算朝向夹角、阈值逐节点配 | 新 BT 装饰器 | ~60 行 |
| 4 | `bLockFacingDuringAttack` + loose tag `Status.AttackFaceLock`（近战根类 ctor true）激活挂/结束全路径摘 | `UCBaseEnemyAttack` 三根类 | ~12 行 |

tag 注册：`CTags::Status` 下新增 `AttackFaceLock`（照 AwaitBattle 惯例）。

---

## 7. 多人仇恨分配（已落地，BT 设计直接受益，零新工作）

威胁系统（2026-10-25 落地，commit 3253147）就是多人仇恨分配，2026-11-07 全链路逐行复核：

| 环节 | 实现 | 多人行为 |
|---|---|---|
| 记录 | 伤害库结算成功尾 `ReportDamage(SourceActor, Base×Charge)` | **按来源分键**——每个玩家各占一条威胁表项，AOE/轮流输出各自记账 |
| 衰减 | 懒衰减半衰期 5s，读取时折算 `Value×2^(-Δt/5)` | 停手 5 秒威胁减半，换人接手自然转移 |
| 选择 | `GetPreferredTarget` 折算取最高 | **滞回防抖**：新目标 < 当前×1.2 或未过 3s 最短锁定 → 不切；两人伤害接近不抖头 |
| 死亡处理 | 遍历时清理死亡/失效表项 | 当前目标死亡立即降级最高者；复活后从零重新拉仇恨 |
| 消费 | `UpdateTargetInfo` 第 0 档 → 黑板 `TargetActor` | 三棵树共用同一目标（出招/走位/角度门全跟转火走）；表空回落感知→最近玩家 |
| 网络 | `SetIsReplicatedByDefault(false)`、零 tick | 纯服务器数据零复制，coop 零负担 |
| 资产 | 三 Boss CDO 已 MCP 实读 | `bThreatTargetingEnabled=true`，参数 5s/1.2/3s 就位 |

记录口径（既有用户裁决）：完美闪避/无敌/阵营拒绝早退不记；削韧不计；记参数伤害近似值。

**与面向系统的交互**：转火瞬间（可能 180°）角度门暂拒出招直到转身完成（300~500°/s → 约
0.4~0.6s）——Boss 有自然的"沉默转身期"，恰是新被点名玩家的反应窗口，配合 3s 最短锁定，转火
有过程感。

**边界清单**（没覆盖，知情）：
1. 治疗/辅助不产生仇恨（当前无治疗系统；将来加辅助需补 ReportThreat 接口）；
2. 无嘲讽/强制仇恨机制（坦克式玩法需新 API）；
3. `ClearAllThreat` 当前零调用方（重置全靠实例重建+懒清理，正确；将来要"阶段清仇恨重拉"钩子已备好）；
4. 完美闪避流玩家仇恨贡献为零（高操作反而仇恨低，多人下无伤玩家被无视——既有设计选择）；
5. DoT 若将来不走伤害库则不记（当前全伤害路径都走库）。

coop 另一半——减员狂暴/人数血量缩放在 `ACCoopMatchGameMode` 层，与威胁互补，已落地。

---

## 8. 编辑器搭建步骤（按 Boss 逐个走，一次一棵）

### 8.1 黑板（每 Boss 一张）

1. `Content/ActionDemo/Enemy/Area1/boss/BB_Boris`（已有）核对 / `Enemy/Area2/Boss_Melee/BB_CrunchBoss`、
   `Enemy/Area2/Boss_Range/BB_WraithBoss`（新建）；
2. 照 §1.4 建 5 键（名字一字不差——C++ 侧 FBlackboardKeySelector 按名绑定）。

### 8.2 控制器（Area2 两 Boss 需要；Boris 已有）

1. 新建 `AIC_CrunchBossController` / `AIC_WraithBossController`（复制 `AIC_BorisBossController` 的
   RunBehaviorTree 调用模式，换指自己的 BT/BB）；
2. `BP_CrunchBoss` / `BP_WraithBoss` 的 `AIControllerClass` 指过去（Class Defaults）。

### 8.3 行为树（核心工作量）

1. `BT_BorisBoss`（空壳已建）填图 / 新建 `BT_CrunchBoss` / `BT_WraithBoss`，Blackboard Asset 指自己的 BB；
2. 根 Selector 挂 `UpdateTargetInfo` 服务：三键绑定 + Interval 0.5 + 威胁档默认开（bUseThreatPriority=true）；
3. 出招层按 §2/§3/§4 表逐分支搭：§1.2 模板 + 单元素 tag + 表内窗口/角度门/CD；
4. 走位层按 §1.3 模板：滞回对（两条阈值、None+Self）、MoveTo 勾 Observe、TimeLimit；
5. 检查每个算术装饰器的键选的是 `TargetDistance`（Float），角度门读 `TargetActor`；
   观察中止策略照 §1.1 表；
6. 编译存盘。

### 8.4 C++ 四笔（面向系统，先于或并行于搭树）

按 §6.4 清单实施；`CBTBlackboardKeys.h` 补三常量可同批做。加 UPROPERTY 的改动 Live Coding 打不了
补丁，须关编辑器全量编译。

---

## 9. 验收清单

### 结构验收（每棵树逐项勾）

- [ ] 黑板 5 键齐，名字与 §1.4 完全一致
- [ ] UpdateTargetInfo 挂根，三键绑定正确，0.5s
- [ ] 每个攻击分支：BTT_Attack tag 数组**恰好一个元素**（tag 拼写照 §2~§4 表逐字母核对）
- [ ] 每个攻击分支装饰器：IsSet/窗口/角度门 = Lower Priority；Cooldown = None
- [ ] 每个攻击分支尾部有 Wait（0.35±0.15）；连段子步间 0.2 固定
- [ ] 走位分支：进带 None + 守带 Self 成对；MoveTo 勾 Observe；TimeLimit 2s（Crunch 逼近 3s）
- [ ] 环绕分支绑 FindStrafePos + 前置 RandomStrafeDirection；Wraith 后撤绑 FindBackwardPos
- [ ] Crunch 连段的 Self 守带（可选）决策已记
- [ ] C++ 四笔落地：Boss 转身追踪/角度门生效/近战出招锁向/死亡清 Focus

### PIE 行为验收（每 Boss）

- [ ] 开战前完全静止（AwaitBattle StopLogic 冻结，无巡逻无出招）
- [ ] StartCombat 后出招轮转正常，日志可见按 tag 激活、无并行双招
- [ ] **防饿死**：横移/后撤最久 ~2s 必让位出招
- [ ] **滞回无抖动**：把玩家贴在带边界（如 Boris 600~750）来回踱步，分支不刷切
- [ ] **面向门**：绕到 Boss 背后，近战招不亮、Boss 持续转身追人；转到位即出招
- [ ] **横移朝向**：环绕/后撤全程脸朝玩家（侧身环绕、倒退拉枪）
- [ ] **攻击期语义**：近战招出手后绕身走位可躲横扫；远程招播放中持续追向
- [ ] Boris：远距必吃 RemoteATK/Blast；被拉开 350+ 必突进扑回
- [ ] Crunch：被拉开必 Dashing；贴身连段完整（或按守带决策中途可断）
- [ ] Wraith：贴脸必后撤 + 反制双招；远距弹幕不空窗
- [ ] coop 双人：威胁档转火（打谁谁拉仇恨，5s 半衰、1.2 倍切换阈值、3s 最短锁）；
      转火后有 0.4~0.6s 沉默转身期再出招

### 已知风险（本轮不处理，验收时知悉）

- Wraith 五发弹体（WraithOrb 五件套）未接线——远程 GA 被 BT 激活后**可能零弹体**，
  届时表现是"有施法动作无弹"。属资产接线问题，不是 BT 问题，另开一轮处理。

---

## 10. 后续项（本轮出界，挂账）

1. `CBTBlackboardKeys.h` 补 `TargetActor/TargetDistance/TargetLocation` 常量（小 C++ 改动，可并入四笔）；
2. Boss 攻击蒙太奇前摇段摆 Interruptible Window（当前全项目零命中 = 全部招式全程伪霸体）；
3. `CRotateCharacter` 加敌人分支（`GetTargetRotate` 现只认玩家）后摆进前摇段（前摇细修 polish）；
4. 血量阶段制 v2（黑板 HP% 分支 / 加权随机，冷却/优先级动态化）；
5. Wraith 弹体接线核对（GA → 弹体 BP 引用链）。
