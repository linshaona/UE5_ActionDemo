# Boss BT 搭建进度与踩坑记录（2026-11-08 会话收尾，接 2026-11-07）

> 配套文档：`Boss_BT_设计文档.md`（规格）、`AGENTS.md`（项目长期记忆）。
> 本文记录 BT 程序化搭建任务的中断点、已完成事项、验证结论与踩坑，供下次会话直接续做。

## 〇、2026-11-08 会话结论与断点（最新，先读这节）

### 已完成
1. **Boris Composite_21 删除** ✅：定位方法=全图导出坐标仿射拟合到屏幕（screen ≈ (472.8+0.12x, 318+0.125y)，Root 框例外——BT 编辑器特殊摆放 Root，导出坐标不适用）；本体被 C132/C138 堆叠遮挡 → **方向键微调遮挡节点露出本体**（Down×21 挪开 C138 → 点中本体 (676,460) → Ctrl+C 验名 Composite_21+Decorators175-178 → Delete → Up×21 复位 C138）。全量导出对账：56 共同节点内容零差异（仅 CopySubNodeIndex 顺移+内部实例名重编号），6 tag/连线完好，Composite 12→11。**已保存 + commit 6d2c0ff（含本进度文档 v1）**。
2. **BT_CrunchBoss（boss/Melee）/ BT_WraithBoss（boss/Range）资产创建** ✅：MCP BlueprintTools.create 不支持 BT（非 BP）；computer-use 走 Content Browser（右键空白 → 搜索 "behavior" → Down+Enter → 命名）。黑板用 MCP `ObjectTools.set_properties`（values 为 **JSON 字符串**）挂接成功，`save_assets` 已存盘，**uasset 二进制 grep 验证 BB_CrunchBoss/BB_WraithBoss 引用在盘** ✅。
3. **双树 T3D 粘贴**：gen_bt.py TREE_ASSET 路径已修正（Area2/Boss_Melee → Area2/boss/Melee，Boss_Range → boss/Range）；crunch.txt(822行/53节点) wraith.txt(965行/62节点) 均已粘贴进图，结构与源 T3D 一致。

### 断点：14 个攻击 tag 未配置（粘贴管线丢弃，详见踩坑 §7）
两棵树的 BTT_Attack 实例当前 tag = CDO 默认（NormalEnemy.Normal）。**解锁钥匙已备好：`C:/Users/linsh/Desktop/temp/bt_build/py_set_tags.py`**（程序化按分支 X 排序映射 spec 顺序注入 14 tag + 修黑板 + 强制保存 + 结果写 py_result.txt）。**执行方式任选其一**：
- **人工（30 秒）**：编辑器内按 ` 打开控制台（人工按键可以，合成事件不行）→ 粘贴执行：
  `py exec(open(r'C:/Users/linsh/Desktop/temp/bt_build/py_set_tags.py').read())`
  → 读 py_result.txt 核对 → agent 用导出+grep 复验。
- **或重启编辑器**：Details 面板大概率恢复 → agent 走文档 §三-4 的弹窗键盘流程逐个配（慢但无依赖）。
- 配完后：Save → commit → 继续 §四-3 之后流程（AIC 接线等）。

### 编辑器当前状态（2026-11-08 收尾时）
- 内存：两 BT 资产 dirty（树已贴、tag 缺）；**内存黑板显示 BB_Boris 而磁盘正确**（见 §7-4，重贴后用 py 脚本/重设兜底）；BT_CrunchBoss 标签页已关（资产仍加载）；BT_WraithBoss 标签页开着。
- 磁盘：BT_CrunchBoss/BT_WraithBoss = 空图+正确黑板（旧保存）；粘贴的树**未保存**（只在内存）——重启编辑器不保存会丢粘贴结果，需先重贴或先保存。
- 编辑器进程 pid=26796 未重启；Details 面板在本会话对图节点选中持续空白（上次会话正常，重启可修）。

## 一、任务总览与进度

依据 `Boss_BT_设计文档.md` 程序化搭建 3 棵 Boss 行为树（MCP + computer-use 双通道）：

| 树 | 状态 |
|---|---|
| **BT_BorisBoss**（Area1） | **完成 ✅（结构+6 tag+删 Composite_21+保存+commit 6d2c0ff）**；仅剩 ROOT 手工连线 |
| BT_CrunchBoss（Area2 近战） | **结构粘贴 ✅ + 资产/黑板 ✅；7 个 tag 缺失 ⏳（解锁钥匙 py_set_tags.py）** |
| BT_WraithBoss（Area2 远程） | **结构粘贴 ✅ + 资产/黑板 ✅；7 个 tag 缺失 ⏳（同上）** |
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

### 7. 2026-11-08 会话新增踩坑（均为实测）

- **「粘贴保留 tag」假阳性教训（最重要）**：判断粘贴后 tag 是否存在，**唯一权威 = 带 ExportPath 的活体导出**（Ctrl+C 后剪贴板以 `Begin Object ... ExportPath=` 开头）。gen_bt.py 的源 T3D 本身带 tag 且无 ExportPath——若导出环节 Ctrl+C 失败（焦点不在图面板等），剪贴板残留粘贴源，解析出的「tag 完好」是假阳性。本会话 crunch 首贴「7 tag 存活」即此假阳性，浪费一轮排查。
- **T3D 粘贴管线无条件丢弃 BTT_Attack 实例的 GameplayTagContainer**（活体导出确认，双树各 7 个 tag 全丢，实例回退 CDO 默认 NormalEnemy.Normal——瓦片上截断的 `TagName="C...` 是 Normal 默认而非目标 tag，勿凭瓦片文本误判）。上会话 Boris 的 tag 是粘贴后**人工经 Details 弹窗逐个配的**，不是粘贴带的。
- **Details 面板本会话对 BT 图节点选中持续空白**（选中框正常、面板全黑；上次会话正常）→ tag 弹窗流程不可用。点击节点/框选/双击均无法唤出。疑似编辑器会话级故障，重启可解（未验证）。底部 Cmd 输入框合成点击/输入/粘贴全部无效（真人在场按 ` 键打开控制台不受影响）。
- **内存黑板显示 BB_Boris 而磁盘正确**：MCP set_properties 挂黑板后读回正确、save_assets 落盘后 uasset grep 验证正确；但编辑器内存态（Root 瓦片文本 + MCP 读）显示 BB_Boris。黑板面板键名无法区分（两套黑板键相同）。机制未查清；兜底 = py 脚本里统一重设 blackboard_asset 后强制保存。
- **BT 资产根 refPath**：`/Game/.../BT_X.BT_X`（资产同名根对象），不是 `.Behavior Tree`（后者报 not valid Object）；图内子对象路径 `BT_X.BT_X:Behavior Tree.BehaviorTreeGraphNode_Task_N.BTT_Attack_C_N` 对 MCP ObjectTools 仍 not valid Object（BP 生成子对象软路径解析不了，上会话结论复现）。
- **MCP set_properties 的 values 参数是 JSON 字符串**（如 `'{"blackboardAsset":{"refPath":"..."}}'`），请求体必须带 id（省 id 报 Invalid request id）。
- **UIA 无障碍树对 UE 只暴露窗口元素**（element_count=1），graph 面板内全部靠截图+坐标；app.drag 不产生 Slate 框选（down+up 无移动事件），框选/拖节点不可用；**方向键微调可用**（选中节点后 Down/Up 以固定步长移动，21 Down+21 Up 精确复位实测）。
- **Content Browser 创建 BT 流程（UE5.8 实测）**：右键空白 → 菜单搜索框自动聚焦（**右键后先截一帧再打字**，否则菜单被抢焦关闭）→ 输入 "behavior" → Down+Enter → 直接建资产（无黑板选择对话框）进入重命名态 → 输入名称 Enter。黑板事后用 MCP set_properties 挂。
- **窗口尺寸会变**（用户操作/布局变化）：2582×1390 → 2422×1042，光栅坐标映射随之失效——每次大动作前必须重新截图校准，勿跨帧复用坐标。
- **编辑器窗口可能被暂时隐藏**（用户最小化等），getScreenshot 报 "Screenshot unavailable"——等窗口恢复即可，勿盲目重试。
- MCP 会话 id（`e2f1d6cf40bb26ee17e7b7b0fc24623c`）本会话始终有效，未失效。

## 四、下次会话待办（按序）

1. **解锁 14 个 tag**（钥匙 = `C:/Users/linsh/Desktop/temp/bt_build/py_set_tags.py`，见 §〇断点）：人工控制台跑 `py exec(...)` 或重启编辑器后走弹窗流程。跑完读 py_result.txt + 活体导出复验（tag 应全部出现）+ uasset grep 复验。
2. 若粘贴树丢失（编辑器重启未保存）：重贴 gen_bt.py 输出（tag 会被丢，正好由 py 脚本补）；若在（保存过）：直接下一步。
3. Save 双树 → commit（含本进度文档）。
4. AIC_CrunchBoss / AIC_WraithBoss EventGraph 接 RunBehaviorTree（复制 AIC_BorisBossController 模式，可用 MCP BlueprintTools 写图——BP 图不受 BT 图限制）；BP_CrunchBoss / BP_WraithBoss 的 AIControllerClass 指向 → commit。
5. Save All + 按设计文档 §9 验收 → 请用户为三棵树手工拖 ROOT→根选择器连线（粘贴无法建立，共 3 条）。
6. 出界项（设计文档 §10）：Wraith 弹体接线、Interruptible Window、GA 侧重构等，本轮不做。
