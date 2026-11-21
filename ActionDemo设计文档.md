# ActionDemo 项目设计文档

> 面向解说的系统设计总览。UE 5.8 / GAS / C++ 为主、蓝图配置为辅的多人动作游戏 Demo:
> 连段普攻、蓄力重击、剑气/冲击波、完美闪避、锁定、韧性破韧倒地、击飞、协作讨伐 Boss(支持单区多 Boss 编队/双 Boss)。
> 三种对局模式:单人 / Coop(4 人,多区域检查点)/ PvP(2 人)。

---

## 1. 总体架构与设计哲学

### 1.1 一条铁律:C++ 写机制,蓝图写配置

所有系统遵循同一分层:**C++ 承载机制与规则,蓝图/资产只承载数据与差异**。典型模式:

- `UCKnockdownState`(C++ 类,构造函数自配置 Infinite 时长 + 授予 tag)→ 各角色 BP **零配置**;
- `UCGC_Knockdown`(C++ cue 类,定义倒地表现流程)→ `GC_Combat_Knockdown_Player`(蓝图资产,只配蒙太奇引用);
- 感知参数、leash 距离等 → C++ `UPROPERTY` 声明并给默认值,BP/节点上改数值。

**判断一个东西放不放 C++ 的四条标准**:

1. 要访问 C++ 内部状态(GAS tag、角色存活标记、锁状态)吗?→ C++
2. 服务端高频执行吗?→ C++
3. 会被多种角色/未来内容复用吗?→ C++ 基类
4. 纯装配、排布、数值吗?→ 留在蓝图/资产

### 1.2 服务器权威 + 各端本地表现

- 逻辑(伤害、状态、锁)只在服务器结算;玩家技能按 GAS 策略做本地预测(LocalPredicted),客户端预测成立后经 Server RPC 对齐(连段切段、锁定、重击收招均有专用 Server RPC);
- 表现(蒙太奇、音效、粒子)通过 GameplayCue 广播,**各端本地自治播放**,不依赖复制时序;
- 需要本地预测的物理(击飞初速)用专用 Client RPC 同步(§6.3)。

### 1.3 联机形态

纯局域网 **Listen Server + 直连 IP**(无在线子系统/会话系统),默认端口 7777;控制台命令与 UI 菜单两条建房路径。详见 §13。

---

## 2. 角色框架

```
ACharacter
└─ ACBaseCharacter          核心:GAS 接入、存活标记、击飞/破韧倒地状态、布娃娃、死亡复活边沿
   ├─ ACPlayerCharacter     玩家:GAS 代理到 PlayerState、Enhanced Input、锁定/原地转向/镜头
   └─ ACBaseEnemyCharacter  敌人:自持 ASC(Full 复制)、头顶血条、尸体销毁
      ├─ ACNormalEnemy      普通敌人(属性/技能/行为全在蓝图与行为树)
      └─ ACBossEnemy        Boss(独立骨骼、默认免疫击飞、人数血量缩放)
```

### 2.1 ASC 挂载与复制模式(重要设计决策)

| 角色 | ASC 位置 | 复制模式 | 原因 |
|---|---|---|---|
| 玩家 | **ACPlayerState** 上 | Mixed | 跨 pawn 存活:重生换 pawn 不丢属性/药水/标签;Owner=PlayerState 满足 Mixed 前提 |
| 敌人 | 角色自持 | **Full** | AI 无 Owner 连接,Mixed 模式远端客户端拿不到血量/Dead tag |

### 2.2 ACBaseCharacter 关键机制

- **死亡/复活边沿**:`OnHealthChanged`(服务端+各客户端各一次)——HP≤0 且存活 → 死亡边沿(置 bAlive=false、清击飞态/蒙太奇缓存/技能锁、清倒地定时器、`OnDied()`);旧值≤0 的新值 → 复活边沿,反向清理。死亡/复活边沿是**所有状态系统的统一退出路径**;
- **布娃娃**:死亡启用(胶囊 NoCollision + Mesh Ragdoll);复活恢复——按 `MeshCanonicalRelativeTransform`(PostInitializeComponents 捕获的 authored 姿态)重挂 Mesh、还原碰撞 profile、恢复移动;
- **击飞状态**:起飞时暂存并清零 `BrakingDecelerationFalling`(1500)/`AirControl`(0.35)(否则抛物线退化成直上直下/被输入拧弯),所有退出路径恢复;
- **落在其他 Pawn 头顶不算落地**:向外弹开重滞空(0.6×水平速 + 0.5×Z 速);真实落地水平速度 ×0.25 后解状态;
- **击飞技能锁**:`KnockdownStateEffect` 默认 `UCKnockdownState`,句柄记角色 + **8s 超时兜底 Timer**,正常由起身蒙太奇末尾 Notify 解锁;
- **表现缓存**:cue 各端播放时把蒙太奇回写角色运行时缓存(`CacheLaunchedMontages`),落地跳段/起身播段都读缓存。

### 2.3 玩家角色特有

- Enhanced Input 全套(§17);锁定(`CLockedTargetComponent`,§16);
- **原地转向**:锁定且从运动转静止(Speed2D≤10)延迟 0.5s、偏角 >45° 时按 90°/180° 分段播转身蒙太奇,`ServerPlayTurnSection → Multicast` 同步,移动即打断;
- 完美闪避镜头:拉镜到 ArmLength 260、Hold 0.5s、InterpSpeed 6,仅闪避者本机;结束回调 `EndPerfectDodgeCameraZoom` 回弹至 `GetRestingCameraArmLength()`(与 Boss 锁定构图兼容);
- **Boss 锁定动态镜头构图(2026-11-20)**:BeginPlay 记录蓝图弹簧臂基础 `TargetArmLength` 与 `SocketOffset`(位于初始锁定回调之前);监听 `HandleLockedTargetChanged` 检测 `ACBossEnemy`,锁定 Boss 时平滑拉远臂长(`+BossLockOnExtraArmLength=150cm`)并抬高机位(`+BossLockOnSocketZOffset=45cm`,插值速度 `BossLockOnCameraInterpSpeed=5.0`),解锁/切回小怪/死亡平滑回弹;不打断进行中的完美闪避拉近;
- 死亡:自动取消锁定、广播 OnPlayerDied(单人复活倒计时 5s,多人 0——交给死亡 UI);
- HUD/名牌:OnASCInitialized 创建 PlayerWidget;队友名牌 bOwnerNoSee(自己不可见)。

### 2.4 敌人角色特有

- 自持 ASC(Full)+ 服务端 BeginPlay 初始化属性/技能;
- **忽略相机探针碰撞(2026-11-20)**:构造函数对胶囊体与骨骼网格体、且 `BeginPlay` 遍历全 `UPrimitiveComponent` 强制设置 `ECC_Camera = ECR_Ignore`(自动覆盖蓝图资产的碰撞预设差异),防止近身大型 Boss 时弹簧臂被敌人身体挤进脚底;不影响 `Pawn`/`Enemy` 角色间硬碰撞,也不影响走 `ECC_Visibility` 的锁定遮挡检测;
- 头顶血条:距离淡出(2000cm 起渐隐、最后 400cm)×0.15s 节流遮挡射线;隐藏一律 `SetRenderOpacity` 而非 SetVisibility(后者销毁 Slate 包装丢属性委托,血条冻结);
- 死亡 5s 后销毁布娃娃尸体;ActorTag `Enemy`(队伍判定与锁定候选的依据);
- Boss:cue 路由 tag 覆写为 `...Area1Boss` 子标签(Boris 骨骼独立,普通敌人蒙太奇无法驱动);头顶血条默认关(走 HUD 底部 Boss 血条);默认免疫击飞(§6.4)。

---

## 3. GAS 属性体系

| AttributeSet | 属性 |
|---|---|
| `UCBaseAttributeSet` | Health/MaxHealth、Defense、**Poise/MaxPoise**(削韧累加值,UI 取反显示) |
| `UCPlayerAttributeSet` | Stamina/MaxStamina、Mana/MaxMana、ChargeEnergy/MaxChargeEnergy + ChargeEnergyGainRate(蓄力能量系) |

- 初始化:`GE_InitAttribute` 等 Init GE + `CT_InitPlayerAttribute` 曲线表(MaxHealth/Defense/MaxStamina/MaxMana/MaxPoise 各一行,当前值=上限×1.0 模式);
- `PreAttributeChange` 钳制:Health [0,MaxHealth]、Poise [0,MaxPoise]、Stamina/ChargeEnergy/Mana [0,Max];**Max 未初始化(=0)时不钳上限**——防止初始化顺序把值清零(系统"未配置即静默降级"的基础);
- `PostGameplayEffectExecute` 是收口点:首次结算广播初始化委托;**Health/Mana 在此做 BaseValue 二次钳制**(Instant GE——喝药回血/回蓝——无论 ModifierOp 是 AddBase 还是 Additive 都直接改 BaseValue,`PreAttributeChange` 只钳得住 CurrentValue 显示快照,Base 里的溢出量会"存进银行":满蓝喝药后首个耗蓝技能免蓝、满血喝药后首刀白挨;官方模式 `SetMana/SetHealth(Clamp(...))` 写回);Health≤0 → `TryTriggerDeath`;Poise 钳制后 → `TryTriggerPoiseBreak`;
- 全部属性 COND_None + REPNOTIFY_Always 复制。

---

## 4. 伤害管线(核心)

统一入口:`UCCombatDamageLibrary::ApplyDamageEffect(FCDamageEffectParams)`。所有伤害(玩家连段/重击/剑气、敌人普攻/远程/Boss 爆破、三种投射物)都汇到这里,规则只有一份。

### 4.1 流程

```
ApplyDamageEffect
 1. CanDamage 队伍过滤(§14)            → 友军不可伤,整链跳过
 2. 完美闪避(PerfectDodge tag)         → 派发完美闪避事件,完全免伤(最高优先级)
 3. 无敌(Invincible tag)              → 整体拦截
 4. 应用伤害 GE(SetByCaller×4)并结算   → ExecCalc(§4.2)
 5. 打断目标攻击类技能(服务器)
 6. 致死判定(bKillingBlow=Status.Dead) → 致死跳过一切受击表现
 7. 击飞分支(KnockUp/BlowAway/空中Heavy升级;免疫则降级)(§6)
 8. 受击 Cue(RawMagnitude=受击等级,NormalizedMagnitude=卡肉时长)
 9. Event.Combat.Hit GameplayEvent(致死不派发)
```

### 4.2 结算公式(CDamageExecutionCalculation)

- 防御因子:`DefenseFactor = 100 / (100 + Defense)`(实时捕获,不快照);
- **伤害 = Base × max(ChargeMultiplier, 0.1) × DefenseFactor**,保底 1 点;无随机波动项;Base 缺失兜底 10;
- 削韧:同一次结算内 `Poise += PoiseDamage`(SetByCaller 注入),**目标在击飞/倒地锁内(Knockdown tag)不累加**;
- 双保险:伤害库入口与 ExecCalc 都做完美闪避/无敌判定。

### 4.3 SetByCaller 参数契约

| Tag | 含义 |
|---|---|
| `Data.Damage.Base` | 动作值基础伤害 |
| `Data.Damage.ChargeMultiplier` | 蓄力增伤倍率 |
| `Data.Damage.Poise` | 削韧值 |
| `Data.Damage.HitReaction` | 受击等级(兼作致死大击杀判定依据) |
| `Data.Poise.Recover` | 破韧清零注入量(-MaxPoise) |
| `Data.Cooldown.Duration` | 动态冷却时长(剑气连段) |

### 4.4 卡肉(HitStop)

`TriggerHitStop` 的全局 TimeDilation 方案已废弃(多人位置撕裂);现在卡肉时长经 Cue 参数 NormalizedMagnitude 下发,各端本地把受击者+攻击者的 Mesh `GlobalAnimRateScale` 置 0 后定时恢复——不动 TimeDilation,不撕裂。

### 4.5 空中受击区

滞空目标不是全身可命中:击飞浮空中全身可打;**跳跃滞空只有胶囊上半段(腰线以上)可命中**(`IsInAirborneHurtZone`)——贴地扫腿打不到跳跃中的人。

### 4.6 受击打断规则(Boss 伪霸体,2026-10-25)

**语义:默认不可打断,仅前摇的可打断窗口内可打断**。三档:

- 攻击中·窗口外(出招/后摇):**不打断**——伤害库跳过 CancelAbilities,受击蒙太奇(UpperBody 槽位)与攻击蒙太奇并存叠加,顿帧保留;
- 攻击中·窗口内(前摇,`UCInterruptibleWindow` 授 `Window.Interruptible`):打断(= 历史行为:取消攻击 + 受击硬直);
- 非攻击状态:正常受击。

**开关**:`CBaseEnemyCharacter::bAttackHitArmor`(默认 false,`CBossEnemy` ctor 开;普通敌人/玩家保持"受击即打断"现状)。例外不受保护:致死一击、真击飞(未免疫目标实际进入击飞位移;免疫者被击飞级打击退化 Heavy 后仍受保护)、已处 Knockdown(破韧倒地显式让位——破韧那一击 GE 应用先于取消块、锁已挂上,不显式让位则出招 GA 只能靠倒地蒙太奇全停被动终止)。**削韧不受影响**:伪霸体只挡硬直打断,玩家破韧收益完整保留。

**打断机制真相(重要认知)**:历史"被打断"的真正主体是受击 Cue 的 `PlayAnimMontage` → 内部 `Montage_Play` 默认 `bStopAllMontages=true`——**播受击蒙太奇前全停角色所有活动蒙太奇,与槽位无关**,攻击 GA 的 PlayMontageAndWait 被动终止;**不是伤害库的 CancelAbilities**(它按 GA 资产标签匹配,敌人攻击 GA 资产里只有区域招式 tag、未配 Attacking 资产标签,恒空跑;对玩家 GA 才有效)。保护受击:伤害库判定成立时随 Cue 参数下发 `Status.HitReactOverlay`,Cue 收标记改 `Montage_Play(bStopAllMontages=false)` + 手动 JumpToSection——受击蒙太奇(UpperBody)与攻击蒙太奇(DefaultSlot)并存。UpperBody 槽位是叠加的必要条件(不全停时同槽新蒙太奇照样组内顶替)。

---

## 5. GameplayCue 表现路由

**问题**:多人游戏里玩家/小怪/Boris 骨骼不同,同一张蒙太奇不可能通用。

**方案**:每个 cue 语义在 C++ 有一个 cue 类,每个**角色类型**一张蓝图资产;派发不写死 tag,而是读**角色自带的路由 tag**(`HitReactCueTag`/`KnockupCueTag`/`KnockdownCueTag`,C++ 子类构造给默认、蓝图可改、Boss 覆写为 Boss 子标签)。

| Cue 类 | 行为要点 |
|---|---|
| `UCGC_BaseHitReact` | 按攻击者方向折算 4 个受击 Section(斜 45° 归侧/背);击飞级/浮空/锁内跳过蒙太奇(让位击飞/倒地 cue)但顿帧保留;硬直保护受击(HitReactOverlay 标记)改 `Montage_Play(bStopAllMontages=false)` 不顶攻击蒙太奇(§4.6);卡肉消费;玩家子类 `UCGC_PlayerHitReact` 补滞空受击蒙太奇 |
| `UCGC_Knockup` | 置位击飞态 + 回写蒙太奇缓存 + 播 Start 段(§6) |
| `UCGC_Knockdown` | 锁移动 + 倒地蒙太奇 Loop 自循环 + 定时跳 End 段起身(§7) |
| `UCGC_Death` | RawMagnitude≥1 用大击杀死亡蒙太奇;蒙太奇结束前 0.4s(缺失 0.75s)定时提前切布娃娃,防"先站起再瘫倒" |
| `UCPerfectDodge` | 把当前闪避蒙太奇 Section 跳到 "P_" 前缀兄弟段(B_180→P_B_180)+ 本机拉镜 |
| `UCGC_Revive` | 退布娃娃 + 起身蒙太奇(幂等) |
| `UCGC_WeaponSwitchMode` | 找武器 Actor 换模式材质(§10) |

---

## 6. 击飞系统

### 6.1 蒙太奇三段约定

击飞/倒地蒙太奇统一 **Start → Loop → End** 三段(段名常量 `CKnockupSections`/`CKnockdownSections`),Loop 段自循环(衔接配在蒙太奇资产内),滞空/倒地任意时长停在 Loop。击飞落地:`Landed`/模拟端 `OnRep` → `FinishKnockupMontage` 跳 End 段 → End 段末尾 `UCNotify_PlayGetup` 按缓存播起身蒙太奇。

### 6.2 位移与锁

- 位移 `ApplyKnockupLaunch`:方向=攻击者→受击者水平向;力度=基础值(水平 500/垂直 650 cm/s)× 挡位倍率(Small 0.6 / Medium 1.0 / Large 1.5);
- 技能锁:`UCKnockdownState`(Infinite GE → `Abilities.State.Knockdown` tag),`CanActivateAbility` **硬闸一切技能**;解锁四路径:起身 Notify / GA 计时 / 死亡复活边沿 / 8s 超时;
- **根运动剥离**:滞空期 CMC 逐帧清除击飞蒙太奇根运动(End 段的根运动标记会污染滞空段,把抛物线退化成直上直下),落地后 End 段根运动照常。

### 6.3 客户端预测

服务器 LaunchCharacter 后客户端不知道初速,只能靠位置纠错拉扯(击飞一卡一卡)。所以服务器通过 `ClientKnockupLaunch`(Client Reliable)把同一初速发给拥有者本地预测,两端轨迹一致。`ApplyRadialKnockback`(径向击退)同款镜像。

### 6.4 免疫击飞

`Abilities.State.KnockupImmune`。伤害库在击飞分支入口检查:免疫目标**跳过位移/锁 GE/击飞 Cue**,空中 Heavy 升级失效,受击表现**退化 Heavy**(否则受击层会因击飞级跳过蒙太奇导致"挨打无表现"),伤害照常结算。**Boss 类默认免疫**:`ACBossEnemy::BeginPlay` 各端本地挂 loose tag(不复制,而免疫判定在服务端与攻击方预测端都跑,故各端各挂一次)。

---

## 7. 韧性系统(破韧倒地)

**语义:削韧正向累加,饱和即破韧**(UI 从满往空削)。流程:

```
ExecCalc 累加 Poise → PostGameplayEffectExecute 钳制 + TryTriggerPoiseBreak
  (守卫:MaxPoise>0、已饱和、本次正向修改、未死亡、不在锁内)
  → Event.Combat.PoiseBreak → GA_PoiseBreak(ServerOnly):
     1. 套 KnockdownState 锁 GE(与击飞共用)
     2. UCKnockdownRecover 注入 -MaxPoise 清零(走 GE 才复制,UI 韧性条回满)
     3. ExecuteGameplayCue(KnockdownCueTag),NormalizedMagnitude=倒地时长
     4. 服务器 WaitDelay 到期解锁(权威;倒地时长 BP 按角色配,默认 2.5s)
```

倒地表现(全端本地):cue → 锁移动 + 倒地蒙太奇(Loop 自循环)→ 各端本地定时器到期**跳蒙太奇 End 段起身**(End 段就是起身动画,无独立起身蒙太奇)+ 解锁移动。致死一击不破韧。UI:`UCEnemyHealthBarWidget` 可选 PoiseBar,MaxPoise>0 才显示。

---

## 8. 动作窗口系统(AnimNotify 体系)

动作游戏的打击感与流畅感来自"窗口"。全部窗口是 AnimNotify(State),挂在攻击蒙太奇上:

| Notify | 职责 |
|---|---|
| `UCBaseAttackTraceWindow` | **武器扫掠判定**(下详);玩家子类默认读武器插槽 |
| `UCCombatWindow` | 通用 LooseTag 窗口(默认 Window.Combat)——连段推进的"闸门" |
| `UCCancelWindow` / `UCMoveCancelWindow` | 闪避取消 / 移动取消窗口(分别授 Window.Cancel / Window.MoveCancel,**兄弟 tag 互不通用**——层级误匹配防线) |
| `UCInterruptibleWindow` | 攻击可打断窗口(授 Window.Interruptible,摆 Boss 攻击蒙太奇**前摇段**):硬直保护角色(bAttackHitArmor)仅此窗口内受击可被打断(§4.6);与 Cancel/MoveCancel 保持兄弟层级 |
| `UCInvincibleWindow` | 无敌帧(授 Abilities.State.Invincible,伤害库与 ExecCalc 双处拦截) |
| `UCPerfectDodgeWindow` | 完美闪避判定(建议放闪避前 0~0.15s) |
| `UCPreInputWindow` | 预输入:Begin 开窗(不清窗口前输入),End 消费缓存输入触发下一段 |
| `UCWaveComboWindow` | 剑气连段窗口(开/关回调给 CombatComponent) |
| `UCRotateCharacter` | 朝向修正:Tick 内仅 Yaw `RInterpConstantTo`,360°/s |
| `UCSpawnProjectileNotify` / `CSpawnSwordWaveNotify` / `CSpawnShockwaveNotify` | 发射物三件套(§12) |
| `UCNotify_KnockupRecover` / `CNotify_PlayGetup` | 击飞解锁(服务器)/ 起身蒙太奇(各端本地) |
| `UCNotify_SendGameplayEvent` | 蒙太奇关键帧发事件(Boss 爆破用) |

**攻击扫掠细节**:沿刀刃双插槽线性插值采样(默认 5 点)→ 每帧对每个采样点做"上帧位置→当前帧位置"的 15cm 球体 `SweepMultiByChannel`(ECC_Enemy 自定义通道)→ 帧间连续体积不漏快速挥动;过滤链:忽略自己与挂载物 → CanDamage → 空中受击区(腰下不计)→ 窗口内去重 → 命中发 Hit 事件;窗口期挂武器轨迹 Cue,End 移除。**仅权威端执行**。

---

## 9. 死亡与复活

- 致死 → `TryTriggerDeath`(守卫重复)→ `Event.Combat.Dead` → **GA_Dead**(ServerInitiated):服务器加 Status.Dead loose tag(**显式 TagAndCountToAll 复制**;客户端不得本地加,防重生后计数残留锁死)→ 取消全部技能 → 锁移动(玩家保留鼠标视角,不停 CMC tick 防远端动画冻结)→ GC_Dead(RawMagnitude=死亡类型 0 普通/1 大击杀,NormalizedMagnitude=布娃娃开关,Instigator=击杀者);
- **大击杀判定**:致死伤害 ≥ 50,或受击等级 ≥ Heavy → 大击杀死亡蒙太奇;
- **死亡/复活策略在 GameMode 层**(角色/UI 不持策略):`ACGameMode::GetRespawnCountdown`(single 默认 5s,联机对局覆盖为 0)/`RequestPlayerRespawn`(single=FindPlayerStart 回出生点;联机覆盖拒绝,复活由对局接管);角色 OnDied 只向本地端广播 GM 给的倒计时;
- 复活:`OnRep_Alive` true 边沿即各端本地恢复;**服务器唯一复活原语 `RespawnAtTransform`**(内部先 `PlayerState::ResetForRespawn` 清死亡标签/回填药水,再传送 + init GE 重施 + Revive cue)——single 死亡 UI、coop 检查点复活共用同一条路径;
- **药水**:存 PlayerState(跨 pawn 存活),默认各 2 瓶,复活按"魂类元素瓶规则"回填;扣减统一入口 `ConsumePotion(EPotionType)`(转发 ConsumeHp/ManaPotion),仅服务器扣减——喝药 GA 生效帧调用(详见 10.1)。

---

## 10. 玩家技能体系

| 技能 | 类 | 机制 |
|---|---|---|
| 普攻连段 | `UCNormalAttack`(基类)+ 每段独立 GA 资产 | **四段 × 四种攻击模式(A~D)**:每段 GA 的 ActivationRequiredTags 配"当前模式 tag + 连段窗口 tag"(token 化消耗);蒙太奇上 CombatWindow 开闸、PreInputWindow 缓冲预输入;模式切换 `AddAttackMode/SubAttackMode` 循环取模,服务器权威,SetAttackMode 先移除旧模式 GE 再动态授新 tag,武器变色走 Cue |
| 跑攻/空攻 | 动态改派 | CombatComponent 按状态决议:下落 → AirAttack tag,冲刺 → RunAttack tag |
| 重击 | `UCHeavyAttack` | 蓄力:起手挂 Infinite 蓄能 GE(0.05s 周期累加 ChargeEnergy)+ 体力消耗 GE,体力耗尽强制未蓄满出招;释放=松手事件或满蓄;**倍率:未满在 [1.2, 2.0] 按能量比插值,满蓄固定 2.0;受击等级:未满 Heavy / 满蓄 KnockDown(可直接扫倒)**;蒙太奇跳段区分满/未满 |
| 剑气连段 | `UCWaveAttack` | 单 GA 四段(bRetrigger + 连段事件跳段);**冷却设计**:激活/重触发绝不挂 CD,连段终结才按段数施加整体 CD(SetByCaller 动态时长),被打断则开 2.0s 保留窗,到期施加中断 CD;客户端切段经专用 RPC 同步服务器(服务器不跳会按错误段位施加 CD 复制回客户端);近战命中按比例回 ChargeEnergy |
| 闪避 | `UCDodge` | 激活即取消三类攻击;胶囊对 Pawn Ignore(穿人);按输入方向选 Section;攻击中需 Window.Cancel 才可取消闪避;前几帧 PerfectDodgeWindow → 完美闪避:完全免伤 + 慢动作(0.2 倍率 / 0.25s)+ 拉镜 + 蒙太奇跳 P_ 段 |
| 冲刺 | `UCSprint` | 键盘冲刺/闪避二合一键:按住 0.3s 判定为冲刺,提前松开=闪避;体力 GE 持续消耗,耗尽即断 |
| 跳跃 | `UCJump` | 攻击中禁用;落地即结束 |
| 喝药 | `UCDrinkPotionAbility`(C++ 基类)+ GA×2 薄资产 | 详见 10.1 |

### 10.1 喝药(2026-11-16 落地)

**架构:公共逻辑全在 C++ 基类 `UCDrinkPotionAbility`(ServerOnly),两张 GA 资产只做差异化配置**(`PotionType/BottleMesh/BottleRelativeTransform/HealEffectClass/MontageToPlay`——HP 药=SM_HPBottle+GE_DrinkHpPotion,Mana 药=SM_BPBottle+GE_DrinkManaPotion);激活 tag 沿用 `Input.DrinkHpPotion/DrinkManaPotion`,输入层零改动;加新药=复制一张资产改 4 个值。恢复量不进 GA——`GE_DrinkHpPotion/GE_DrinkManaPotion` 引用 `CT_Potion` 曲线表(`Hp`/`Mana` 两行)。

**激活流程**(服务器单点):SetPotionVisual(瓶 Mesh+Transform 复制,先于蒙太奇→ANS Begin 时瓶子已就位)→ SetDrinkingPotion(true,复制)→ **ExecuteGameplayCue(GameplayCue.Combat.DrinkPotion)** 广播表现(蒙太奇经 `SourceObject` 携带,角色 avatar 塞 Instigator/EffectCauser 双兜底)→ 服务器本地 PlayMontageAndWait(保完成/打断回调驱动 EndAbility)→ 生效帧事件 `Event.Potion.Apply`(蒙太奇内 `UCNotify_SendGameplayEvent` 发出,全端各发各的、只有服务器有 GA 在听)→ `PlayerState::ConsumePotion(EPotionType)`(失败静默跳过)+ ApplyGameplayEffectToOwner(HealEffectClass)。

**表现**:cue 资产 `GC_Combat_DrinkPotion`(父类 `UCGC_DrinkPotion`)客户端本地 `Montage_Play`(Authority 跳过防双播;DefaultSlot 全身,受击 PlayAnimMontage 全停顶替=可被打断→打断时生效帧未到=**不扣药不加血**,魂类语义);MyTarget 三级解析 MyTarget→EffectCauser→Instigator(防 cue 管理器把 avatar 解析成 PlayerState——ASC 挂 PlayerState 架构下真实风险)。药瓶组件 `ACPlayerCharacter::PotionMeshComponent` 挂 `hand_l_Drink` socket(编辑器侧调姿),默认 HiddenInGame,**显隐必须走 SetHiddenInGame**(与 SetVisibility 双门闩);显隐由蒙太奇内 `UCShowPotionNotifyState`(Begin 显/End 隐,打断时 End 照常触发不残留)驱动,类型无关(Mesh 已由复制状态换好)。

**门禁(方案A:地面普通移动族可喝)**:`CanActivateAbility` 硬闸直查——滞空(CMC `IsFalling()`,覆盖跳跃/坠崖/爆风掀翻;跳跃 GA 只活跃到落地、坠崖无 GA,标签不可靠必须查移动状态)+ 翻滚/攻击族 ASC 标签(Dodging/Attacking/HeavyAttacking/WaveAttacking);死亡/击飞倒地/受击硬直/BossIntro 由 `UCBaseAbility` 现有硬闸统一拦截。**互斥**:`Status.Drinking`(ctor Owned+Blocked + 硬闸兜底,连按/换键连喝拒绝)。**移动减速**:CMC `DrinkSpeed=200`,`GetTargetMaxSpeed()` 顶部优先于冲刺(喝药中按冲刺不加速),载体=Replicated bDrinkingPotion(IsBeingLaunched 同款"服务器置位、CMC 查询"),速度回弹走既有 FInterpTo。

⚠️ **两条排坑记录**:
1. **ExecuteGameplayCue 对未注册 tag 静默空路由**(无警告无日志全端失效)——cue 资产(`GC_Combat_DrinkPotion` 的 gameplayCueTag=GameplayCue.Combat.DrinkPotion)必须存在且 tag 精确匹配;排查客户端表现黑屏先查资产在不在,别急着怀疑复制链(ServerOnly GA 的 PlayMontageAndWait 不复制到客户端是预期行为,表现广播本来就应走 cue;首版误诊为 ASC 挂 PlayerState 通道不可靠,实际死因就是资产没建)。
2. **Instant GE 的 ModifierOp 不影响行为**——AddBase/Additive(Add Final)都直接改 BaseValue,下拉框区别只对 Duration/Infinite GE 有意义;"满蓝喝药首招免蓝"的修复点在属性集 PostGameplayEffectExecute 的 Base 收口(见 §3),不在 GE op。

预输入闭环:输入先写 PreInputTag;PreInputWindow End 时统一消费(`HandleGameplayEvent` 触发下一段);取消/换段时主动清空——连段按早了不丢输入。

---

## 11. 敌人 AI

### 11.1 结构

```
ACBaseEnemyController(C++):感知(视野参数 UPROPERTY)+ 巡逻配置 + 行为树接入
行为树(BP 资产):树结构排布;敌人 GA 由 BP 行为树任务按 Abilities.Enemy.* tag 激活
C++ BT 节点:UCBTService_RandomLocation(巡逻落点)、UCBTService_PatrolLeashMonitor(越界监听)
ACPatrolZone(关卡 Volume):任意笔刷形状的巡逻区
```

### 11.2 巡逻:区域 Volume + 双兜底

- `ACPatrolZone::GetRandomNavigablePoint`:包围盒内拒绝采样 → 笔刷体内判定 → 投影 navmesh(垂直取包围盒中垂面 + 全高投影);全失败保留旧点自愈;
- **双兜底**:指认了 Zone 就在区域内取点;没指认则以出生点为圆心的可达随机点。

### 11.3 软追击 + 硬 leash

- 追击可离开巡逻区(软约束);`UCBTService_PatrolLeashMonitor` 挂 Root,每 0.5s 写 `OutOfRange` + `PatrolAnchor` 两个键(独占写者,无残留);
- 树上分流:`[OutOfRange==true]` 回家分支(最高优先级,abort 低优先级)→ 追击分支 → 巡逻分支。越界瞬间干净中断追击、拉回后自动恢复。

### 11.4 键名契约

`CBTBlackboardKeys` 常量头是键名唯一权威;节点内键引用一律 `FBlackboardKeySelector`(编辑器下拉 + 类型过滤)。

### 11.5 敌人突进攻击(三形态突进)

`UCEnemyDashAttack`(继承 `UCEnemyNormalAttack`)= 突进骨架,位移形态经两个虚钩子由子类定制:`LaunchDashMovement`(发起,基类默认=弧线)+ `UpdateDashMovement`(随退出轮询同 tick 的推进钩子)。骨架统一负责:目标解析(激活瞬间最近玩家 `ResolveDashTarget`,AI 黑板目标接入点)、30Hz 退出轮询(**命中退出**=挥空不断招 / **距离退出**=MaxDashDistance 800 / **落地退出**=空中→地面跳变,Dist2D 防弧顶抬升误触发)、DashMaxDuration 3s 硬超时兜底、收招统一跳 DashEndSection 由蒙太奇自然播完(不直接 EndAbility,保证收招动画播完 + Attacking 标签配平)、**突进全程冲刺者胶囊 MoveIgnore 玩家**(落点锁玩家位置,防高速砸进玩家胶囊被双方 Blocking 弹飞;EndAbility 全路径恢复;禁"基类胶囊全局穿透"方案——角色间硬碰撞是手感基准)。

| 形态 | 类 | 服役 | 机制要点 |
|---|---|---|---|
| 弧线扑击(基类默认) | `UCEnemyDashAttack` | Boris DistantATK_P1 | `SuggestProjectileVelocity_CustomArc` 按 `DashArcParam`(0.5)解初速 → `LaunchCharacter`;目标中途移动不跟踪,飞行时长由弧线数学决定 |
| **直线加速** | `UCEnemyStraightDashAttack` | Crunch Dashing(Area2) | 激活瞬间锁水平方向切 **Flying** 移动模式(豁免重力/地面摩擦/坡度,轨迹严格直线;save/restore),推进钩子持续写速度:初速 600 + 加速 2000/s² 封顶 1800;新增**卡墙退出**(连续 3 帧实际位移 << 预期位移,防单帧误判);bExitOnLand 贴地突进自然不触发 |
| **跃砸(两段式)** | `UCEnemyLeapSlamAttack` | Boris DistantATK_P2 | 前段开口向下抛物线,落点=发动瞬间目标位置(预判锁定,目标跑开砸空由落地/超时兜底);顶点拦截(竖直速度过零)清 XY 速度**笔直加速下坠**,落地跳变退出收招,落地伤害走蒙太奇 hit 通知管线。**蒙太奇同步模式**(默认开):弹道时间轴由 AttackMontage 长度 × 比例锚点驱动(ApexTimeRatio 0.343 / LandTimeRatio 0.571,起跳/顶点/落地与动画逐帧同拍,动画起跳须在第 0 帧)——定时长 × 定高度反解重力 g=2h/t² 与初速(临时改 GravityScale,退出/结束恢复;爬升段与下砸段独立解算);关闭同步 = 纯物理参数模式(ApexHeight 500 定高度 + PlungeSpeed 1200 定下砸初速),时长物理自然决定不对拍 |

- **职责划分(设计决策)**:GA 只负责"扑出去"一件事——距离门禁(参考值下限 350 / 上限 1500)、落点回收(DashStopDistance 200)、何时触发等战术决策全部归行为树层(BT 任务按 tag 激活前自行判定),`CanActivateAbility` 不做距离判断;
- **方案取舍**:RootMotionSource 方案(`ApplyRootMotionMoveToActorForce`)实测出现"激活成功但零位移、无任何告警"的静默失败,暂弃;MotionWarping 路线(要求动画自带 root motion + 蒙太奇 MotionWarping notify 窗)留作打击感升级方向——步频与位移匹配、观感更好,代价是资产制作约束与时长绑死动画段。

### 11.6 Boss 目标选择:威胁(伤害仇恨)档(2026-10-25)

`UCThreatComponent` 挂敌人基类**恒记录**(写入在伤害库 `ApplyDamageEffect` 结算成功尾部 `ReportDamage(Base×Charge)`;CanDamage 拒绝/无敌/完美闪避早退不记,削韧不计入);消费在 `UCBTService_UpdateTargetInfo` 新增第 0 档(黑板三键与 BT 图零改动,失败回落感知档/最近玩家档):

- **指数衰减模型**(弃硬滑动窗口):懒衰减零 tick——每来源存(累计值, 最后时刻),读取按半衰期折算 `Value × 2^(-Δt/HalfLife)`,老伤害逐渐遗忘、最近伤害权重大,无硬窗口边界伤害突失引发的莫名转头;
- **滞回防抖**(在组件 `GetPreferredTarget`,不配则两人伤害接近时 Boss 抖头):新目标折算威胁 ≥ 当前 × SwitchRatio 且已过最短锁定时长才切换;当前目标死亡/失效立即降级;
- **参数**(Boss BP 的组件面板可调,勿硬编码):HalfLife **5s** / SwitchRatio **1.2** / MinLockTime **3s**;`bThreatTargetingEnabled`(消费开关)`CBossEnemy` ctor 开,普通敌人仅记录不消费("无目标节奏化攻击"不变);
- 纯服务器数据零复制(写入权威端、消费 BT 仅服务器);开战前/BossIntro 演出期无伤害记录 → 表空 → 自然走兜底,行为与历史一致。

---

## 12. 发射物三件套

| | ACProjectile(投射物) | ACSwrdWaveActor(剑气) | ACShockwaveActor(冲击波) |
|---|---|---|---|
| 形态 | 球 r=15 | 扁宽盒 (20,110,35) | 无碰撞体,逐帧环带判定 |
| 速度 | 1800 | 2200/2500 | 初速 1200 + 加速 3000,封顶 3500,半径 900 消散 |
| 命中 | Overlap → CanDamage → 空中受击区 → 伤害库 → 销毁;撞墙播特效销毁 | Overlap → CanDamage → **去重穿透**(默认无限穿透) → 伤害库;**命中回能 15** | 每帧环带检测(防漏帧)→ **高度窗 |ΔZ|≤200(跳太高可躲)** → 遮挡射线(不穿墙) → **距离降挡**(~250cm 外挡位降一档) |
| 默认参数 | 由 Notify/GA 注入 | 同左 | Base 25 / 削韧 20 / KnockUp / Tier Large |
| 复制 | 移动复制 | 移动复制 | **只复制半径/特效参数**(OnRep 驱动表现,移动本地算) |

---

## 13. 多人模式(单人 / Coop / PvP)

### 13.1 联机底座

- **GameMode 继承架构**(coop = single 完整玩法 + 联机扩展,非平行分支):`ACGameMode`(single 基类,BP_Gamemode 直接继承,统一挂 `ACGameState`、持有区域流程/预置敌人认领/死亡复活策略)→ `ACMatchGameMode`(Abstract 联机扩展层:PreLogin 限人数/PostLogin 分队/重开旅行)→ `ACCoopMatchGameMode`(人数血量缩放/减员狂暴/全灭重置延迟)/`ACPvPMatchGameMode`;角色/UI 层模式判据一律 `UCGameFunctionLibrary::GetMatchMode`(无 ACGameState 时兜底 Single),**禁止 NetMode 判据**(listen server 上拓扑≠模式);
- Listen Server + 直连 IP,端口 7777(自定义端口须覆写 `FURL::UrlConfig.DefaultPort`——**UE 不消费 URL 的 ?port=**);
- `CNetCommands`:控制台命令建房(`ActionDemo.HostCoop/HostPvP [地图] [端口]`、`ActionDemo.Join <IP>`、`BeginMatch/RestartMatch/StopHost`、调试 `KillBoss/KillPlayers/GotoRegion`(传送玩家到指定区域圈心,测区域流送)——KillBoss/KillPlayers 血量置 0 后**显式派发 Dead 事件**,直写属性绕过 PostGameplayEffectExecute 不会触发 GA_Dead;Single 也挂 `ACGameState`,Boss 登记路径同样可用;
- `CGameInstance`:加入生命周期(10s 超时兜底)+ 断线自动回主菜单;`ACGameState`(NetUpdateFrequency=10):MatchMode/MatchPhase/Winner/Boss/倒计时/重开确认/ReplicatedRegionIndex,委托驱动 UI;
- **联机底层版本校验(2026-11-21)**:
  - **校验源**:`Config/DefaultGame.ini` 的 `[/Script/EngineSettings.GeneralProjectSettings].ProjectVersion`(初始 `1.0.0`,对外发包递增)与 `CGameInstance.cpp` 的 `CNetworkProtocolVersion`(涉及 RPC/属性复制等不兼容协议改动递增,经 `FNetworkVersion::SetGameNetworkProtocolVersion` / `SetGameCompatibleNetworkProtocolVersion` 写入 `FGameNetworkCustomVersion`),同引擎 `NetCL` 一并由 `FNetworkVersion::GetLocalNetworkVersion()` 生成 CRC32 校验和(不覆写 `GetLocalNetworkVersionOverride`,保留引擎兼容性校验及 `-networkversionoverride=` 双端测试开关);
  - **握手拦截**:引擎底层在无状态握手(`StatelessConnectHandlerComponent`)与控制通道(`NMT_Hello` → `NMT_Upgrade`)调用 `FNetworkVersion::IsNetworkCompatible`,版本不匹配在进入 `PreLogin` 和地图加载前即直接拒绝;
  - **失败反馈**:`UCGameInstance::HandleEngineNetworkFailure` 识别 `OutdatedClient`/`OutdatedServer`/`NetChecksumMismatch`/`NetGuidMismatch`,打印含 `ProjectVersion`/`ProtocolVersion`/`LocalChecksum` 的警告日志并将中文提示透传至 `OnJoinRoomResult` → `UCMultiplayMenuWidget::OnJoinFinished`(对局中触发协议校验错位则走断线兜底返回主菜单)。

### 13.2 对局流程

```
建房/加入 → WaitingForPlayers(加入顺序命名 Player1..N,自动分队)
  → 区域进圈门禁(Single=本地玩家,Coop=全员;先推 GS.ReplicatedRegionIndex 驱动全端流送,
    子关卡加载完成后认领预置敌人并挂 `Status.AwaitBattle`)→ [首进区域:BossIntro 入场 CG]
  → BeginMatch(区域模式 Single/Coop 用 CG 替代倒计时,直接进 StartCombat;仅 PvP 走 Countdown 5s)
  → InProgress(StartCombat 先切 InProgress 再解冻敌人,防 BT 同步触发 CanDamage 撞 BossIntro 硬闸罚站 5s)
  → CoopVictory / CoopDefeat / PvpFinished / SingleVictory
重开两条路:房主 RestartMatch;或结果页全员确认(AddRematchConfirmation→全员确认→自动旅行)
```

### 13.3 Coop(4 人,多区域检查点制)

- **ACCoopRegion** 关卡 Actor:RegionIndex、开战圈半径(默认 900)、EnemyClaimRadius(默认 1800,persistent 摆放兜底)、BossSpawnPoint(+600)/RevivePoint(-600)子组件(EditorOnly 可视化)、RegionLevel(区域专属内容子关卡,敌人应预置其中)、IntroSequence(`ULevelSequence` 入场 CG 资产引用);旧的 BossClassOverride/ExtraBosses 动态生成配置保留为兼容字段,新流程不再消费;
- **区域内容按需流送**(进入才加载,离开卸载):`RegionLevel` 子关卡**按世界坐标原地搭建**(加载恒等变换,空 = 无独立内容直通)——全员进入区域 N 开战圈时 GM 推 `GS.ReplicatedRegionIndex`(服务器权威复制;GameMode 仅服务器存在,流送必须全端各自执行),各端 `ApplyRegionStreaming` 加载实例 `Region_N`/`SetIsRequestingUnloadAndRemoval` 卸载其余(任意时刻至多当前区域内容在内存);**加载完成前不开局**(`IsRegionContentLoaded` 门禁,未配置/加载失败视为就绪防卡死);中途加入客户端经 OnRep 自动补载;区域失败重置不改流送(索引没变)。区域间过渡地面/灯光/NavMeshBoundsVolume/PlayerStart/区域标记本体必须留 persistent;
- 等待阶段**可参战玩家全在开战圈**才自动开局(Single=本地玩家,Coop=全员;倒下者被等待)。GM 只按子关卡包名/`Region_N` Actor 标签/认领半径扫描并**认领预置敌人**,不再 `SpawnActor`;认领后挂 `Status.AwaitBattle` 冻结 AI、移动、技能与伤害,StartCombat 先切 `EMatchPhase::InProgress` 再统一解除;
- **Boss 入场 CG(BossIntro 阶段,2026-11-20 接线定型)**:仅区域**首进**播放(GM `IntroPlayedRegions`;失败重载重打、重进不播,重开旅行重建 GM 自然清空)。`ACCoopRegion.IntroSequence`(`ULevelSequence` 硬引用)配置演出,GM 从序列 MovieScene 播放区间自动换算时长(空序列/无 Boss 编队=本区无 CG 直接开战,服务器计时兜底)。演出期**三重环境冻结**——技能侧 `UCBaseAbility::CanActivateAbility` 拒绝敌我非死亡技能(GA_Dead 豁免)、伤害侧 `CanDamage` 整体拒绝、各端本地 `ACPlayerController::SetBossIntroViewing` 监听阶段广播锁移动/视角并以 `bAutoPlay=false` 创建本地 `ULevelSequencePlayer`(相机轨道 Camera Cut 自动接管 ViewTarget,无复制负担);在 `Play()` 前经 `ACGameState::GetRegionStreamingWorld` 与去 PIE 前缀(`UWorld::RemovePIEPrefix`)的 `RegionLevel` 原资产路径调用 `SequencePlayer->SetSourceActorContext(...)`,确保 `ULevelStreamingDynamic` 按 `Region_N` 重命名加载的子关卡内 Boss Possessable 能被引擎定位器正确解析(主关卡相机因资产路径不同仍走主关卡解析,互不干扰)。播完或跳过 → `BeginMatch` 直接开战(区域模式取消 5s 倒计时,退出时先 0.4s 混合切回玩家视角再停播销毁序列 Actor 防黑屏帧);跳过命令 `ActionDemo.SkipIntro`(服务器/单机直接结算,客户端经 `ServerSkipBossIntro` RPC 上报,任一玩家跳过即全端结束);
- **预置敌人归档到 RegionLevel 子关卡**:Level0 的 Region0_Env/Region1_Env 各预置两只 Boris,并打 `Region_0`/`Region_1` Actor 标签;persistent 关卡不放会被认领的敌人;
- Coop 在共享认领流程上补 Boss 策略:每只血量 = 基础 ×(1+(玩家数-1)×0.5)×Mul^(Boss只数-1),PerBossHealthScaleMul 防总血量随只数翻倍;
- **区域敌人全灭** → 非最终区:死亡队友本区复活点归队、推进下一区;最终区:Single→SingleVictory,Coop→CoopVictory;**减员狂暴**:PartnerEnrageGE(可为空)在 Boss 减员时对存活搭档施加,表现走 GE 通用 GameplayCue 通道;
- 区域通关/重置统一清 GS BossEnemies 登记(登记为数组,与 HUD 血条条目一一对应;GetBossEnemy 兼容返回首只存活者);
- **CoopDefeat 不是终局**:Coop 全灭 → 2s 区域重置倒计时(广播 UI)→ 卸载并重载当前 RegionLevel(恢复全部预置敌人)→ 重新认领并挂待战 → 全队检查点复活(沿复活点 160cm 间距展开防胶囊挤飞)→ 回等待阶段;Single 由死亡 UI 倒计时结束后触发同一重载流程;
- **复活永不销毁重建角色**(重建会丢一次性 ASC 初始化广播);已旁观者重新 Possess。

### 13.4 PvP(2 人)

满 2 人自动倒计时;出生标签 PvP_A/PvP_B;死亡仅启动 3s 判负定时器,到点按存活方结算、双倒判平局;对局中退出 → 剩余者立即获胜。

---

## 14. 队伍与伤害过滤

- `GetActorTeamId`:带 EnemyTag → 1(敌人恒 1 队);玩家 → PlayerState::TeamId(Coop 全员 0,PvP 0/1);
- `CanDamage`:待战(`Status.AwaitBattle`)来源/目标一律拒绝;Single 队伍过滤放行;双方 TeamId 有效时**仅跨队可伤** → Coop 无友伤、PvP 跨队互伤;
- 锁定候选:玩家位置 ECC_Enemy 球形 Overlap → 候选 = 带 EnemyTag 的 Actor 或 PvP 下 CanDamage 通过的敌方玩家 → 屏幕内 + 可见性射线。

---

## 15. UI 体系

通用模式:C++ 出逻辑与事件,WBP 子类只做样式;控件 `BindWidgetOptional` 按名摆放、缺省跳过。数据源三类:ASC 属性委托 / ACGameState 复制状态 / PlayerState。

| Widget | 要点 |
|---|---|
| CPlayerWidget | 玩家 HUD 伞容器,自动发现并注入所有嵌入的属性条/药水控件 |
| CEnemyHealthBarWidget | 敌人头顶血条(宿主推送初始化);可选 PoiseBar;死亡自动隐藏 |
| CBossHealthBarWidget | HUD 底部目标血条条目:自驱动 0.5s 三级解析(PvP 对手 → Single/Coop 读 GS 登记 → 旧地图无登记时扫场兜底);支持容器推送模式(SetExternalTarget 跳过自解析) |
| CBossGroupHealthBarWidget | Boss 血条容器:0.5s 把 GS.BossEnemies 编队同步成条目列(一 Boss 一条,双 Boss 两条);未登记/PvP 回落单条由条目自解析 |
| CLockOnReticleWidget | 纯 C++ NativePaint 画呼吸圈(无贴图);Screen 空间挂在**目标**身上,遮挡靠深度测试,仅锁定者可见 |
| CMatchOverlayWidget | **纯 C++ 构建控件树**(无需 WBP);对局阶段/倒计时;单机返回空文本 |
| CTeamListWidget / CTeammateRowWidget | Coop 队友列表:0.5s 轮询 GS PlayerArray 做行增删,行内血量/倒下事件驱动 |
| CPotionCountWidget | 数据源=PlayerState 药水委托(非 ASC 属性) |
| CDeathWidgetSingle / Multi | 单人=复活按钮(倒计时读 `ACGameMode::GetRespawnCountdown`,复活调 GM `RequestPlayerRespawn` 重载当前区域并回检查点;无区域旧图回出生点);多人=旁观入口 HUD;两者按 MatchMode 分支显示 |
| CMatchResultWidget 及子类 | 结果基类管输入接管(防 UIOnly 跨旅行残留冻结);CoopResult 仅在 MatchMode==Coop 时响应 CoopDefeat/CoopVictory;Single 的临时 CoopDefeat 重置态与 SingleVictory 不弹 Coop 结算页;PvP 重开=双方确认流 |
| CSettingsWidget | 读写 `UCGameUserSettings`(灵敏度 0.1~3.0、锁定转向 1~10、音量分离、帧率上限默认 60、VSync 等),持久化到 Saved/Config |

---

## 16. 锁定系统(CLockedTargetComponent)

- **评分选目标**:`屏幕中心归一距 × 0.6 + 距离归一 × 0.4` 取最低;搜索半径 3000cm;须屏幕内 + 可见性射线无遮挡;
- 切换目标:屏幕向量与摇杆方向点积 >0.5(约 90° 锥),切换 CD 0.85s;
- **自动解锁**:死亡/超半径/遮挡持续 0.3s(宽限)才断;验证 15Hz;死亡判定双路:Status.Dead tag + 复制血量 ≤0 兜底(远端 loose tag 不可靠);
- 镜头:仅本地端 RInterpTo 追转,Pitch 偏移默认 -20°(用户设置可调);锁定时禁用手动视角;
- **锁定镜头防钻底与贴身防甩镜(2026-11-20)**:三层协同解决近身打大型 Boss 时镜头被挤进脚底/地面——
  1. 敌人侧 `ACBaseEnemyCharacter` 构造与 `BeginPlay` 遍历全 `UPrimitiveComponent` 强制 `ECC_Camera = ECR_Ignore`(§2.4),防弹簧臂探针撞敌人身体回缩钻脚底;
  2. `LookAtLockedTarget` 追踪约束:水平距离 `< LockOnMinTrackingDistance(120cm)`(贴身/翻滚穿裆/Boss 跃砸落头顶)时冻结 Yaw 防 180° 甩镜,仅保 Pitch 在安全俯角区间;限制目标点相对玩家纵向差值在 `[-LockOnMaxTargetDownOffset(-150cm), +LockOnMaxTargetUpOffset(+80cm)]`,且在 `120~450cm` 贴近区间内把向上偏移平滑衰减到 0;最终目标 Pitch 经 `FRotator::NormalizeAxis` 归一后硬钳位在 `[MinLockedPitch(-40°), MaxLockedPitch(-5°)]`,杜绝仰角转正将弹簧臂压入地面;
  3. 玩家侧 `ACPlayerCharacter` 锁定 `ACBossEnemy` 时平滑拉远弹簧臂(`+150cm`)并抬高 `SocketOffset.Z`(`+45cm`),且与完美闪避拉近无缝共存(§2.3)。
- 网络客户端预测 + Server RPC 对齐;bIsLocked/CurLockedTarget 均复制。
- **标记锚点(小白点脱位修复,2026-10-24)**:锁定标记 `LockOnWidget` 曾挂胶囊固定偏移——属"站姿标定",快速位移 GA(冲刺前倾/俯冲团身)期间身体大幅偏离胶囊轴,体型越大越明显,表现为小白点**脱位**。现 `PostInitializeComponents` 换挂网格体 `LockOnAnchorName`(骨骼/插槽二选一填名,`DoesSocketExist` 两者都认,默认 `spine_03`;UE4 Mannequin 与 Paragon 在役骨架同名已验证)+ `SnapToTargetNotIncludingScale` 钉骨骼原点,随姿势走;骨骼缺失回退胶囊锚点打 Warning。**选型记录**:不选 head——转头/甩头高频抖动全传导给标记(实测"乱飘"),上胸骨骼是稳定与跟姿势的平衡;**坐标系陷阱**:BP 视口可拖偏移是"胶囊空间"语义,换挂后失效(KeepRelative 方案被否决回退)——当前形态=Snap 钉骨骼原点、位置不可拖,微调位置换骨骼名;改动此区域 UPROPERTY 须关编辑器全量编译(Live Coding 打不了补丁)。

---

## 17. 输入体系(Enhanced Input)

- **分层**:Controller 只管 IMC 装载/暂停菜单/旁观 IMC(动态叠加、离开卸下);**gameplay 技能输入全在角色**(SetupPlayerInputComponent);
- **IA 清单**(BP_PlayerCharacter 赋值):Move/Look/MouseLook/Jump/Dodge/Sprint/DodgeOrSprint(键盘二合一)/Lock/SwitchTarget/NormalAttack/HeavyAttack/WaveAttack/AddAttackMode/SubAttackMode/DrinkHpPotion/DrinkManaPotion/Walk/Pause;旁观新增 FlyUp/FlyDown(其余复用);
- 具体键位在 IMC/BP 资产中配置(C++ 不写死);
- 暂停菜单 bTriggerWhenPaused;死亡时拒绝呼出。

---

## 18. 资产与命名约定

| 约定 | 规则 |
|---|---|
| C++ 类 | `C` 前缀(`CBaseAbility`、`CCombatDamageLibrary`),带引擎 `U`/`A` 前缀 |
| GameplayCue | `GC_` 前缀,`/Game/ActionDemo/AbilitySystem/GameplayCue/{Player,Enemy}/`,**每角色类型一张** |
| 蒙太奇 | `AM_` 前缀;击飞/倒地统一 Start/Loop/End 三段,Loop 自循环 |
| GE / 曲线表 | `GE_` / `CT_` 前缀 |
| 行为树 | `BT_`/`BB_`/`BTS_`/`BTT_`;C++ 节点按 `Enemy/BTTask`、`Enemy/BTService` 分目录 |
| 输入 | `IA_` 前缀,`Content/ActionDemo/Input/Actions/` |
| 契约值 | tag / 黑板键名 / 蒙太奇段名 → C++ 常量头(Tags.h、CBTBlackboardKeys、CKnockupSections);数值 → 曲线表/节点 UPROPERTY |

---

## 19. 数值速查表(代码默认值,均可在 BP/节点覆盖)

| 类别 | 数值 |
|---|---|
| 移动 | 常速 500 / 冲刺 700 / 行走 150 cm/s;JumpZ 500;AirControl 0.35;地面摩擦 8;加速度 1200;转身 500°/s(敌人 600°/s) |
| 击飞 | 水平 500 / 垂直 650 cm/s;挡位倍率 0.6/1.0/1.5;锁超时兜底 8s |
| 伤害 | 公式 = Base × max(蓄力倍率,0.1) × 100/(100+Defense);默认 Base 10 / 削韧 10 / 卡肉 0.05s;大击杀阈值 50 |
| 重击 | 倍率 [1.2, 2.0] 插值,满蓄 2.0;未满 Heavy / 满蓄 KnockDown |
| 剑气 | 4 段,连段保留 2.0s;命中回能 15;弹速 2200/2500 |
| 冲击波 | 1200 + 3000 加速封顶 3500;最大半径 900;高度窗 ±200;~250cm 外降挡;Base 25/削韧 20 |
| 突进 | DashArcParam 0.5(0 贴地直线~1 高抛,越大弧顶越高滞空越久);MaxDashDistance 800(途中收招上限);DashMaxDuration 3s 兜底;行为树参考:门禁 350~1500、落点回收 200 |
| 威胁 | 半衰期 5s / 切换阈值 ×1.2 / 最短锁定 3s(Boss BP 组件面板可调);Boss 伪霸体 bAttackHitArmor 默认开(普通敌人/玩家关) |
| 锁定 | 搜索 3000cm;评分 0.6/0.4;切换 CD 0.85s;断锁宽限 0.3s;验证 15Hz;Pitch 偏移 -20°;Pitch 硬钳位 [-40°, -5°];目标高度差 -150~+80cm(向上偏移 120~450cm 衰减);贴身保护 120cm;Boss 锁定构图 +150cm 臂长 / +45cm SocketZ / 插值速度 5.0 |
| 完美闪避 | 慢动作 0.2 倍率 / 0.25s;镜头 260 / 0.5s |
| Trace | 采样 5 点;球半径 15cm;通道 ECC_Enemy |
| UI/其他 | 敌人血条淡出 2000/400cm;尸体 5s;药水默认各 2;旁观速度 3000cm/s |
| 喝药 | 减速 DrinkSpeed=200(GetTargetMaxSpeed 最高优先级,含冲刺);回复量 CT_Potion(Hp/Mana 行);药瓶 hand_l_Drink socket 缩放 0.7(编辑器侧调) |
| Coop | 血量缩放 +50%/额外玩家;编队单只血量 ×PerBossHealthScaleMul^(只数-1);区域半径默认 900;Boss 前移 600/编队附加点间距 500;复活间距 160cm;失败重置 2s |
| PvP | 判负定时 3s;满 2 人自动开局 |
| 倒计时 | PvP 开局 5s(Single/Coop 区域模式由入场 CG 替代倒计时,播完或无 CG 直接开战);加入超时 10s |
| 曲线表 | CT_InitPlayerAttribute(MaxHealth/Defense/MaxStamina/MaxMana/MaxPoise)——具体值在编辑器内配置,待补 |

---

## 20. 踩坑记录(教训即设计)

1. **`ActivateOnGiven` 自动激活陷阱**:基类构造给所有子类默认打该标签 + ASC 授予时自动激活 → 触发器型 GA(破韧)被授予瞬间自激活,开局全员倒地。**默认标签会传染所有子类,触发器型能力必须显式清掉**。
2. **蓝图覆盖 ActivationBlockedTags 会冲掉基类默认**:死亡/Knockdown 硬闸不依赖容器数据,直接在 `CanActivateAbility` 判 tag,死亡技能按资产标签豁免。
3. **击飞一卡一卡**:客户端移动自权威 → 专用 Client RPC 同步初速本地预测;径向击退同款。
4. **loose tag 不复制**:免疫/死亡等需跨端一致的状态,要么各端本地各挂(BeginPlay 无 authority 门),要么显式 TagAndCountToAll 复制 + 显式移除。
5. **受击与击飞蒙太奇互相顶掉**:受击层看到击飞级主动跳过蒙太奇;击飞免疫时受击等级必须退化 Heavy,否则"挨打无表现"。
6. **Live Coding 对 UPROPERTY 布局变更不可靠**:增删 UPROPERTY 必须完整重建 + 重启。
7. **构造函数创建 GE 组件不能走 FindOrAddComponent**(空名 NewObject 断言):必须 `ObjectInitializer.CreateDefaultSubobject`。
8. **直写属性绕不过状态机**:调试命令血量置 0 不触发 GA_Dead——必须显式派发 Dead 事件(属性集的 PostGameplayEffectExecute 才是事件源)。
9. **WidgetComponent SetVisibility 会销毁 Slate 包装**:丢 ASC 属性委托导致血条冻结——隐藏一律 SetRenderOpacity。
10. **UIOnly 输入模式跨 ServerTravel 残留**:重开后输入冻结——结果页隐藏/销毁时统一恢复输入模式。
11. **敌人 ASC 必须 Full 复制**:Mixed 下远端拿不到血量/Dead tag。
12. **根运动污染击飞滞空段**:蒙太奇 End 段根运动标记会把抛物线退化成直上直下——滞空期 CMC 逐帧剥离根运动。
13. **蓝图子类无法精确 IsA 匹配失效场景**:WaveAttack 到期回调用 IsA(GA_WaveAttack_C) 遍历定位(精确类引用失效的兜底)。
14. **UE 不消费 URL 的 ?port=**:自定义端口须开局前覆写 FURL 默认端口。
15. **`PlayAnimMontage` 默认全停所有蒙太奇**(`Montage_Play` 的 `bStopAllMontages=true`,与槽位无关):历史受击打断的真正主体;叠加/分层表现必须显式传 false(§4.6)。顺带:伤害库 `CancelAbilities` 对敌人 GA 恒空跑(按 GA 资产标签匹配,敌人 GA 未配 Attacking 资产标签),对玩家 GA 才有效。
16. **攻击 GA 监听 Hit 事件 = 自伤回环**:监听 tag 与受击事件同源(伤害库也给受击者派发 Event.Combat.Hit),GA 存活期间(如伪霸体保护模式)受击事件触发"自己打自己"循环至血尽——四个攻击 GA 加 `Instigator==自己 && Target!=自己` 镜像防御;**今后任何监听 Hit 事件的 GA 必带这对防御之一**(受击侧 UCHitReact 是反向镜像)。
17. **径向击退(`ApplyRadialKnockback`)漏置位击飞态**:只 LaunchCharacter、不套 Knockdown 锁也不置 IsBeingLaunched → 被掀翻滞空被 NormalAttack 误判为可操作空中态、点攻击打出下落攻击——补 `BeginLaunchState`(正规击飞由 UCGC_Knockup 表现层置位)+ NormalAttack 滞空分支拦截(主动跳跃才有空中攻击资格)。
18. **ExecuteGameplayCue 对未注册 tag 静默空路由**:cue 资产不存在/tag 不匹配时无警告无日志全端失效(连服务器本地都不执行)——"客户端表现黑屏"先查 cue 资产在不在、tag 精确匹配,别急着怀疑复制链;喝药 GA 排查一整轮,死因就是 GC 资产没建(首版误诊为 ASC 挂 PlayerState 通道问题)。
19. **Instant GE 的 ModifierOp 不影响行为**:AddBase/Additive(编辑器显示 Add (Base)/Add (Final))都直接改 BaseValue,下拉框区别只对 Duration/Infinite GE 有意义;"满蓝喝药首招免蓝/满血喝药白挨一打"的根因是 Base 溢出"银行"(PreAttributeChange 只钳显示快照)——修复点在属性集 PostGameplayEffectExecute 的 BaseValue 二次钳制(§3/§10.1),改 GE op 无效。
20. **流送重命名子关卡下 LevelSequence Possessable 解析失败**:`ULevelStreamingDynamic` 按 `Region_N` 重命名加载子关卡后,`ULevelSequencePlayer` 默认按原包名解析找不到子关卡内的 Boss 实例(表现为相机照常走轨但 Boss 站桩不动)——以 `bAutoPlay=false` 创建播放器,在 `Play()` 前通过 `ACGameState::GetRegionStreamingWorld` + 去 PIE 前缀(`UWorld::RemovePIEPrefix`)的原资产路径调用 `SetSourceActorContext(...)` 即可正确定位子关卡内 Boss,主关卡相机因资产路径不同不受影响(§13.3)。
21. **BossIntro 直切开战后 Boss 罚站 5 秒**:`ACGameMode::StartCombat` 若先调 `ReleaseRegionEnemies()` 再切 `EMatchPhase::InProgress`,重启行为树会同步触发 `UpdateKeyInfo → CanDamage()` 撞上 `BossIntro` 硬闸,黑板写空落入 `BTTask_Wait(5s)`——必须**先切 `InProgress` 再解冻敌人**(§13.2)。
22. **大型 Boss 近身锁定镜头钻地/怼脚底**:默认 `Pawn`/`CharacterMesh` 阻塞 `ECC_Camera` 会把弹簧臂顶回敌人脚底,叠加锁定追踪无 Pitch 上限与贴身距离保护时仰角转正直接把镜头压进地面——由敌人全组件忽略 `ECC_Camera`(BeginPlay 遍历覆盖 BP 预设)+ 锁定追踪贴身冻结 Yaw/目标高度差限幅与近距衰减/Pitch 硬钳位 `[-40°, -5°]` + 锁定 Boss 拉远抬高构图三层协同根治(§2.3/§2.4/§16)。

---

## 21. 待补充(解说前可完善)

- 曲线表 CT_InitPlayerAttribute 各行具体数值(编辑器内可查);
- 键位表(在 IMC/BP 资产中配置,可截图;喝药 1/2 键已在 IMC_BaseInputMapping_Keyboard);
- GE_DrinkHpPotion 的 ModifierOp 改 Add (Final) 与 Mana 那张对齐(行为等价,纯一致性;§10.1 排坑 2);
- 各连段取消窗口/攻击判定窗口的帧数据(蒙太奇上逐段标注);
- Boss 各攻击蒙太奇前摇段摆 Interruptible Window(逐招,资产侧;Area2 双 Boss 受击蒙太奇槽位已 UpperBody 化);
- Coop 关卡的区域摆位图(BT_BorisBoss 行为树结构图)。
