# Boss BT 搭建进度与踩坑记录（2026-11-07 会话收尾）

> 配套文档：`Boss_BT_设计文档.md`（规格）、`AGENTS.md`（项目长期记忆）。
> 本文记录 BT 程序化搭建任务的中断点、已完成事项、验证结论与踩坑，供下次会话直接续做。

## 一、任务总览与进度

依据 `Boss_BT_设计文档.md` 程序化搭建 3 棵 Boss 行为树（MCP + computer-use 双通道）：

| 树 | 状态 |
|---|---|
| **BT_BorisBoss**（Area1） | **结构粘贴完成 ✅；6 个攻击 tag 配置完成并导出验证 ✅；残留节点 Composite_21 未删 ⏳；未 commit** |
| BT_CrunchBoss（Area2 近战） | 未开始（黑板 BB_CrunchBoss / 控制器资产已建，见 commit d1ed23e） |
| BT_WraithBoss（Area2 远程） | 未开始 |
| AIC_CrunchBoss / AIC_WraithBoss 接 RunBehaviorTree | 未开始 |
| BP 双 Boss 的 AIControllerClass 指向 | 未开始 |
| Save All + 验收 + 3 条 ROOT 手工连线 | 未开始 |

### Boris 树当前精确状态（以剪贴板导出 verify_boris4.txt 为准）

- 结构 = boris.txt 贴入的 55 节点（11 Composite + 26 Decorator + 2 Service + 16 Task + Root），装饰器栈/Cooldown/距离阈值均已回读验证正确。
- 6 个 BTT_Attack 实例 tag **全部正确**（Tags.cpp 原名）：
  - Task_110（优先1 Blast）→ `CTags.Abilities.Enemy.Area1.Boss.Special.Blast`
  - Task_116（优先2 RemoteATK）→ `CTags.Abilities.Enemy.Area1.Boss.Ranged.RemoteATK`
  - Task_123（优先3 P2 跃砸）→ `CTags.Abilities.Enemy.Area1.Boss.Melee.Distant.P2`
  - Task_130（优先4 P1 弧扑）→ `CTags.Abilities.Enemy.Area1.Boss.Melee.Distant.P1`
  - Task_136（优先5 M02）→ `CTags.Abilities.Enemy.Area1.Boss.Melee.M02`
  - Task_142（优先6 M01）→ `CTags.Abilities.Enemy.Area1.Boss.Melee.M01`
- **唯一残留**：旧图遗留孤立节点 `BehaviorTreeGraphNode_Composite_21`（BTComposite_Sequence + 4 Decorator，无任何连线）。
  - 粘贴坐标 (X=224, Y=352)；装饰器签名 `Decorators 175-178`：`TargetActor is Is Set` / `≤1500` / `≥350` / `TargetActor is Is Not Set`，**无 Cooldown 芯片**（这是与 P1/P2 分支区分的关键）。
  - 曾误删 Composite_112（RemoteATK 分支）一次，Ctrl+Z 已恢复并导出复核（12 Composite 齐全）。

### 下次恢复的第一件事

1. 打开 BT_BorisBoss，定位并删除 Composite_21（建议方案见 §三-7）。
2. Save（注意弹出的 Autosave 倒计时，点 Cancel 手动控制）→ git commit。
3. 之后按设计文档 §3/§4 搭 Crunch / Wraith 两棵树（gen_bt.py 改 TREE 名即出对应 T3D）。

## 二、工作文件位置

- 生成器与验证快照：`C:/Users/linsh/Desktop/temp/bt_build/`
  - `gen_bt.py`：T3D 生成器（TREE_ASSET 已配 boris/crunch/wraith 三棵树路径）
  - `boris.txt`：Boris 树最终版 T3D（856 行，55 节点）
  - `verify_boris*.txt`：历次「全选→Ctrl+C→读剪贴板」导出快照（boris4 = 最新全量正确态）
  - `shot_*.png` / `crop_*.png`：computer-use 截图与像素分析素材
- MCP：`http://127.0.0.1:8000/mcp`，会话 id 每次握手重新取（本会话用 `69fde34649a22100905b1085b1e6398f`，重启编辑器后失效）。

## 三、踩坑记录（按主题，均为实测）

### 1. T3D 粘贴路径的固有特性

- **粘贴无法建立 ROOT→根选择器连线**（外部 LinkedTo 被剥离）→ 每棵树需用户手工拖一次 ROOT 线，共 3 次。
- **粘贴整体平移**：T3D 内 NodePosX/Y 的相对布局保留，但整体被加一个常数偏移（本次 ≈ (-1348,-568)），且粘贴节点获得新 GUID。做屏幕坐标推算时不能用 boris.txt 的绝对坐标当屏幕锚点，要用「当前屏幕上已确认节点」做锚点拟合比例。
- **tag 值静默丢失**：T3D 里 `Gameplay Tag Container=(GameplayTags=((TagName="...")))` 粘贴后 tag 为空。
- **「空 tag」的真相（重要）**：T3D 导出时**等于 CDO 默认值的属性不序列化**。BTT_Attack_C 的 CDO 默认 tag = `CTags.Abilities.Enemy.NormalEnemy.Normal`（普通敌人），所以导出里 tag 为空的实例实际持有 NormalAttack 默认值，**配 tag 前必须先删这个默认 chip**，否则容器里双 tag（BTT_Attack 会从容器取 tag，双值会污染招式选择）。
- 节点名在粘贴后保留 T3D 里的名字（Task_110 等），但**删除再 undo 后节点名可能重编号**，不要长期依赖名字做屏幕定位，用导出+截图双重确认。

### 2. 本会话修正的两个历史错配（教训：先导出全量对账，再动手）

- 上会话把 Blast 配在了 **Task_123（P2 分支）**；本会话初期又把 Blast 配到了 **Task_116（RemoteATK 分支）**——两次都是「按屏幕位置猜节点」导致的。最终以「全选→复制→解析剪贴板 T3D→逐实例比对」的导出验证循环为准全部修正。
- **分支身份的可靠判据**：装饰器栈里的 Cooldown 数值（Blast=CD20 / RemoteATK=CD8 / P2=CD12 / P1=CD10 / M02=CD6 / M01=CD4）+ 距离阈值文本，比节点屏幕位置可靠得多。
- 6 个攻击任务与分支的归属（由 Composite→Out 连线解析确认）：106→110/111(Blast)、112→116/117(RemoteATK)、118→123/124(P2)、125→130/131(P1)、132→136/137(M02)、138→142/143(M01)。

### 3. MCP 对 BT 图编辑无能为力（已验证的边界）

- `ObjectTools.get_properties` 对 BT **资产根**正常（如读出 blackboardAsset=BB_Boris）；对**图节点**（`:Behavior Tree.BehaviorTreeGraphNode_Task_110`）能解析对象但读属性报 "could not be read"；对**粘贴后的任务实例子对象**（`...Task_110.BTT_Attack_C_110`）报 "not valid Object"。
- `list_properties` 对图节点**静默失败**（返回 error schema 但 isError=None）。
- 结论：BT 图内操作（改 tag、删节点）走 computer-use；MCP 用于资产级读写。工具集全名必须带前缀（`editor_toolset.toolsets.object.ObjectTools`），参数结构 `{instance:{refPath}, properties:[...]}`。

### 4. computer-use 操作 UE 编辑器的关键经验

- **帧过期陷阱**：截图帧在隔了其它工具调用后会过期，点击会落错位置（表现为「点了没反应+鼠标位置诡异」）。**观察与点击必须同一单元，动作前重新截图**。
- **点击策略**：默认策略对 Slate 小控件（chip 的 X、小节点）经常无效；**`strategy:"event"` 才可靠**。但 event 策略要求目标窗口可激活，**owned popup（tag 下拉弹窗）无法被 event 点击**（报 could not be atomically raised）——弹窗内只能走键盘。
- **tag 下拉弹窗的键盘操作流**（已验证）：弹窗打开后搜索框自动聚焦 → 直接打字过滤（如 `Area1.Boss.Special`）→ Down 进入树并逐行下移 → Space 勾选/取消 → Escape 关弹窗。
  - 行数→Down 次数：7 行树（`Area1.Boss.Special`/`Ranged.RemoteATK`/`Melee.M02`/`Melee.M01`）= **8×Down**；8 行树（`Melee.Distant.P2`/`Melee.Distant.P1`）= **9×Down**。**Space 前必须截图确认高亮行**——树的展开状态会让首行落点漂移（本次曾在弹出树里误勾出 `Enemy`/`NormalEnemy` 父级 tag，清了三轮才干净）。
  - 弹窗里蓝色高亮 ≠ 键盘焦点，Space 作用于键盘焦点行，两者可能错位（打地鼠事故根源）。
- **chip 的 X 按钮位置跟随文本宽度**，不是固定坐标：长截断 chip 的 X ≈ (1236,158)，短 chip（如 `CTags.Abilities`）的 X ≈ (1121,158)。**用 PIL 扫描亮像素列定位**（Details 行 y≈150-168、x 1040-1275，亮列簇 = 文本/X/箭头），命中率高。
- **Ctrl+F 查找器**：按节点名匹配，结果树形展示（含子节点）；**只索引树内可达节点，孤立节点搜不到**（Composite_21 搜 "Sequence" 无结果）。双击结果行可跳转+选中节点；单击只高亮行。行序与创建顺序无关（实测 row1=P1）。
- **Autosave 倒计时**：资产长时间脏会弹「Autosave in 3 seconds」，点 Cancel 保留控制权。
- **Delete 键风险**：删除前必须确认选中项（Details/图上橙色框）。本次误删 Composite_112 教训：Ctrl+Z 可救，但**每次结构性操作后立即全量导出对账**才是保险。

### 5. 验证循环（本任务的核心保险）

「图内全选（点空白处→Ctrl+A）→ Ctrl+C → Git Bash 读剪贴板（`cat /dev/clipboard`）→ Python 解析」得到权威 T3D 快照，用于：
- 逐实例核对 6 个 tag（见 §一）；
- 确认 Composite 数量与名字（误删 Composite_112 就是这一步抓到的）；
- 提取 Composite_21 的装饰器 CachedDescription 签名。

### 6. 其它

- tag 真名以 `Source/ActionDemo/Public/GameplayTags/Tags.cpp` 为准：`Melee.Distant.P1/P2`（带点，设计文档写成 DistantP1/P2 是错的）。
- 上会话的「tag UI 配置流程（清 chip→过滤→Return）」在本会话演化为更稳的「event 点 ▼ → 弹窗键盘过滤勾选」；chip 上的 X 小按钮只有像素扫描定位后才点得中。
- Details 面板显示的 chip 文本可能截断（如显示 `CTags.Abilities...` 实为全长 Blast tag），判断容器内容以展开后 chip 行数+导出为准。

## 四、下次会话待办（按序）

1. **删 Composite_21**：Ctrl+F 搜不到它（孤立），建议用「从已确认锚点（如搜 P1 的 Sequence 后按导出相对坐标平移视野）+ PIL 扫紫色/蓝图标簇」定位；或直接在 fit-all 缩放下按 (609,224)-类推算位置小框选后看 Details 签名（4 芯片无 Cooldown）确认后 Delete → 导出验证 11 个 Composite。
2. Save BT_BorisBoss（处理 Autosave 弹窗）→ commit（含本进度文档）。
3. gen_bt.py 生成 crunch.txt / wraith.txt → 各自新 BT 资产粘贴 → 按同样流程配 tag（Crunch: Combo01/02/03/HeavyATK/UpperATK/Dash；Wraith: 五发远程 tag，见 Tags.cpp Area2 段）→ commit。
4. AIC_CrunchBoss / AIC_WraithBoss EventGraph 接 RunBehaviorTree（复制 AIC_BorisBossController 模式）；BP_CrunchBoss / BP_WraithBoss 的 AIControllerClass 指向 → commit。
5. Save All + 按设计文档 §9 验收 → 请用户为三棵树手工拖 ROOT→根选择器连线（粘贴无法建立，共 3 条）。
6. 出界项（设计文档 §10）：Wraith 弹体接线、Interruptible Window、GA 侧重构等，本轮不做。
