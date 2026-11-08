# Boss BT 搭建进度与踩坑记录（2026-11-08 会话收尾，接 2026-11-07）

> 配套文档：`Boss_BT_设计文档.md`（规格）、`AGENTS.md`（项目长期记忆）。
> 本文记录 BT 程序化搭建任务的中断点、已完成事项、验证结论与踩坑，供下次会话直接续做。

## 〇、2026-11-08 会话结论与断点（最新，先读这节）

### 已完成
1. **Boris Composite_21 删除** ✅：定位方法=全图导出坐标仿射拟合到屏幕（screen ≈ (472.8+0.12x, 318+0.125y)，Root 框例外——BT 编辑器特殊摆放 Root，导出坐标不适用）；本体被 C132/C138 堆叠遮挡 → **方向键微调遮挡节点露出本体**（Down×21 挪开 C138 → 点中本体 (676,460) → Ctrl+C 验名 Composite_21+Decorators175-178 → Delete → Up×21 复位 C138）。全量导出对账：56 共同节点内容零差异（仅 CopySubNodeIndex 顺移+内部实例名重编号），6 tag/连线完好，Composite 12→11。**已保存 + commit 6d2c0ff（含本进度文档 v1）**。
2. **BT_CrunchBoss（boss/Melee）/ BT_WraithBoss（boss/Range）资产创建** ✅：MCP BlueprintTools.create 不支持 BT（非 BP）；computer-use 走 Content Browser（右键空白 → 搜索 "behavior" → Down+Enter → 命名）。黑板用 MCP `ObjectTools.set_properties`（values 为 **JSON 字符串**）挂接成功，`save_assets` 已存盘，**uasset 二进制 grep 验证 BB_CrunchBoss/BB_WraithBoss 引用在盘** ✅。
3. **双树 T3D 粘贴**：gen_bt.py TREE_ASSET 路径已修正（Area2/Boss_Melee → Area2/boss/Melee，Boss_Range → boss/Range）；crunch.txt(822行/53节点) wraith.txt(965行/62节点) 均已粘贴进图，结构与源 T3D 一致。

### ~~断点：14 个攻击 tag 未配置~~ → **已解决（2026-11-08 续）**

14 个 tag 已全部程序化注入并保存落盘，四重验证通过：MCP set 返回 true ×14 → get 回读精确一致 ×14 → uasset 二进制 grep 14/14（含 Primary/PrimaryFast/HeavyPrimary 字节级消歧）→ 文件时间戳确认。

- **解锁路径与预想完全不同**：控制台 py 路线死路（UE5.8 Python 缺 `BlueprintGameplayTagLibrary`/`GameplayTagsManager`/`GameplayTag.request_gameplay_tag`，tag 构造 API 全部不存在，v1~v5 五轮迭代全靠它做黑板/保存/诊断）；真正打通的是 **MCP ObjectTools 直改实例**——此前实例路径拼错（假设 outer 是图节点）导致 "not valid Object"；py 探测发现**实例 outer = 资产根对象**，正确 refPath = `包路径.对象名:实例名`（如 `/Game/.../BT_CrunchBoss.BT_CrunchBoss:BTT_Attack_C_111`）→ 对象解析成功，set/get 全通。
- **set_properties 的 values 键必须用带空格的显示名** `"gameplay Tag Container"`（camelCase 键报 could not be set）；值形状 `{"gameplayTags":[{"tagName":"..."}]}`（list_properties 的 schema 给出）。
- **映射键 = 实例名**（粘贴完整保留源 T3D 名：crunch 111/117/123/130/132/134/140，wraith 110/116/123/130/136/142/148，活体导出对验）。X 排序废弃：`UEdGraphNode::NodePosX` 不是 UPROPERTY（反射读全 0），且活体导出坐标有 ±8px 抖动。
- 附带收获：py 强制保存把粘贴的树落盘（空图 1393B → 54KB/61KB），粘贴结果不再有丢失风险。

### AIC 接线与 BP 指向（2026-11-08 续，全部完成）

- **AIC 图写入**：MCP `BlueprintTools.write_graph_dsl`（graph refPath = `BP对象:EventGraph`，code=DSL）+ `set_pin_value` 补 BTAsset 引脚（DSL 字符串字面量没写进对象引脚，readback 显示 `RunBehaviorTree 0`；引脚要按 PinID 结构 `{direction, index_id, node:{refPath}}` 定位、value 传资产路径字符串）。`compile_blueprint` + `save_assets` 后 uasset grep 验证 RunBehaviorTree/BT 引用在盘。
- **接线模式（最小化）**：`EventBeginPlay → RunBehaviorTree(自己的 BT)` + 空 `EventTick`。**没有复制 Boris 的 OnPerceptionUpdated handler**——调查发现它是坏的：handler 写 `Enemy` 键，但 BB_Boris 实际 6 键 = SelfActor/TargetActor/TargetDistance/TargetLocation/MoveToPos/StrafeLeft（MCP keys 读取），**没有 Enemy 键**（BT_BorisBoss 二进制里 6 处 "Enemy" 全是 `CTags.Abilities.Enemy...` tag 子串）；三棵树的键引用全部 ∈ 6 键集合（T3D SelectedKeyName 统计）。该 handler 运行时只会报键不存在的警告，属历史遗留——**Boris AIC 有个待清理项：删 handler 或给 BB 加键，二选一**（本次未动 Boris 资产）。
- **BP 指向**：ObjectTools.set_properties 在 BP 资产根对象上设 `aiControllerClass` = 各自 `AIC_*Controller_C`（Boris 参照模式一致），保存 + 盘面 grep 验证。
- **双通道配合（MCP 开路 + computer-use 验收）**：MCP `OpenEditorForAsset`（参数名 camelCase `assetPath`）开标签页 → computer-use 截屏做图内可视验收（BeginPlay→Run Behavior Tree 连线 + BTAsset 芯片显示 BT_CrunchBoss/BT_WraithBoss + 组件面板确认父类）。注意 Class Defaults 视图的 "Open Full Blueprint Editor" 链接在 (632,78)，(376,27) 是标签页。

### 编辑器当前状态（2026-11-08 收尾时）
- 内存：两 BT 资产 dirty（树已贴、tag 缺）；**内存黑板显示 BB_Boris 而磁盘正确**（见 §7-4，重贴后用 py 脚本/重设兜底）；BT_CrunchBoss 标签页已关（资产仍加载）；BT_WraithBoss 标签页开着。
- 磁盘：BT_CrunchBoss/BT_WraithBoss = 空图+正确黑板（旧保存）；粘贴的树**未保存**（只在内存）——重启编辑器不保存会丢粘贴结果，需先重贴或先保存。
- 编辑器进程 pid=26796 未重启；Details 面板在本会话对图节点选中持续空白（上次会话正常，重启可修）。

## 一、任务总览与进度

依据 `Boss_BT_设计文档.md` 程序化搭建 3 棵 Boss 行为树（MCP + computer-use 双通道）：

| 树 | 状态 |
|---|---|
| **BT_BorisBoss**（Area1） | **完成 ✅（结构+6 tag+删 Composite_21+保存+commit 6d2c0ff）**；仅剩 ROOT 手工连线 |
| BT_CrunchBoss（Area2 近战） | **完成 ✅（结构粘贴+7 tag+黑板+AIC 接线+BP 指向）**；仅剩 ROOT 手工连线 |
| BT_WraithBoss（Area2 远程） | **完成 ✅（同上）**；仅剩 ROOT 手工连线 |
| AIC_CrunchBoss / AIC_WraithBoss 接 RunBehaviorTree | **完成 ✅（MCP write_graph_dsl + set_pin_value，编译+保存+图内可视验收）** |
| BP 双 Boss 的 AIControllerClass 指向 | **完成 ✅（set_properties 指向各自 AIC_C，保存+盘面 grep 验证）** |
| Save All + 验收 + 3 条 ROOT 手工连线 | **剩最后一项（ROOT 连线只能手工）** |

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

### 8. 2026-11-08 续会话新增踩坑（tag 攻坚五轮）

- **py 控制台路线的死路清单（UE5.8 实测）**：`unreal.GameplayTag.request_gameplay_tag`（C++ 静态未暴露）、`unreal.BlueprintGameplayTagLibrary`（模块类缺失）、`unreal.GameplayTagsManager`（缺失）、`UBehaviorTreeGraph` 上无任何黑板属性（dir() 扫描为空）。py 路线仍可用于：ObjectIterator 找实例、set/get_editor_property、EditorAssetLibrary 强制保存、诊断输出到文件。
- **`UEdGraphNode::NodePosX` 不是 UPROPERTY**（反射/get_editor_property 读出来恒 0）；`NodePosY` 是。T3D 活体导出的 NodePosX 相对源坐标偏移非严格均匀（±8px 抖动）→ 一切"按 X 排序映射"都不可靠，**按实例名映射才是正解**（粘贴完整保留源 T3D 名，导出对验）。
- **BTT 实例的 outer = 资产根对象**（`obj.get_outer().get_name() == 'BT_CrunchBoss'`），不是图节点——图节点嵌套只是导出路径的显示格式。由此 **MCP 正确 refPath = `包路径.对象名:实例名`**（如 `/Game/.../BT_CrunchBoss.BT_CrunchBoss:BTT_Attack_C_111`）；漏掉 `.对象名` 段报 "not a valid object path"，嵌图节点路径报 "not valid Object"（旧结论"BP 生成子对象不可解析"实为路径错误）。
- **MCP set_properties 的 values 键 = 显示名**（`"gameplay Tag Container"` 带空格；camelCase `gameplayTagContainer` 报 could not be set）。值形状以 `list_properties` 的 schema 为准：`{"gameplayTags":[{"tagName":"..."}]}`。简单属性（nodeName）可读；struct 属性 get 报 could not be read 但 set/get（显示名）都可用。
- **uasset 二进制 grep 必须 `grep -a`**（无 -a 时 GNU grep 对二进制给出假 0）；前缀重叠 tag（Primary/PrimaryFast/HeavyPrimary）需字节级正则消歧（`Ranged\.Primary(?![A-Za-z])`）。
- **MCP 批量调用会偶发临时失败**（编辑器忙/弹窗期：Parameter error / 属性读失败），同一调用稍后重试即成功——批量脚本必须打印失败原文并重试，别把瞬时失败当真失败。
- **py 脚本改控制流后必须本地 stub 验证**（`stub_test_v4.py` 用假 unreal 模块全流程跑通 + 断言 14 映射），只 py_compile 查不出 else 分支滑落这类逻辑事故（实际踩了一次，白跑一轮）。
- **BB_Boris 软引用残留（未修，无碍运行时）**：两棵树保存后的 uasset 里仍有 `/Game/ActionDemo/Enemy/Area1/boss/BB_Boris` 引用（v2 之前内存异常期的图级缓存被序列化）；`UBehaviorTree.BlackboardAsset` 属性正确（py 读回 + MCP 确认），运行时只用属性值——纯编辑器 UI 显示问题，图对象上无属性可清，暂留。
- **T3D 粘贴管线再次确认丢 tag**：源 T3D 的 GameplayTagContainer 粘贴后必回 CDO 默认（NormalEnemy.Normal）；SET 容器整体替换（回读精确 1 个 tag），无双 chip 污染。

### 9. 2026-11-08 三会话：Boris 树布局重排完成（27 节点全精确落位 + 误删事故与恢复）

**任务**：Boris 树 27 个有位置节点从「堆叠」重排为四行层级（顶层 Selector 128 / 二级 Selector+Wait 320 / 三级 Sequence 512 / 任务行 896），横向按分支拉开。纯 computer-use + 剪贴板导出验证完成，**27/27 位置精确命中**（全量导出对账），资产已保存。

- **目标位表**（全量导出验证）：Selector_101 (−144,128)、Wait_103 (−864,320)、Selector_0/C105 (−624,320)、C106 (−1824,512)、BTT_110 (−2000,896)、Wait_111 (−1648,896)、C112 (−1344,512)、BTT_0 (−1520,896)、Wait_0 (−1168,896)、C118 (−864,512)、BTT_123 (−1040,896)、Wait_124 (−688,896)、C125 (−384,512)、BTT_130 (−560,896)、Wait_131 (−208,896)、C132 (96,512)、BTT_136 (−80,896)、Wait_137 (272,896)、C138 (576,512)、Task_142 (400,896)、Wait_143 (752,896)、Selector_144 (1056,320)、Seq_145 (912,512)、MoveTo_148 (912,896)、Seq_149 (1200,512)、RS_153 (1136,896)、MoveTo_154 (1264,896)。
- **视口管理**：BT 图无拖拽平移可用（左键拖=框选/造 comment、滚轮=缩放、无选择时方向键不平移、水平滚动无效）。可靠路径 = **缩放锚定平移**（滚轮缩放以光标下图点为锚，out 后在别处 in 即净平移）+ 右缘/左缘锚定缩放露出远端内容；Zoom −7 全树可见（缩放步进实测 ≈×0.75/档，非 0.8）。
- **点击命中闭环**：深缩放下瓦片 10~30px 且装饰芯片 hit 区大于视觉，截图目测必偏。正解 = **截图落盘 → PIL 按色带密度扫描出紫色任务块/灰色合成体包围盒 → 按结构序定位 → 点击 → Ctrl+C 剪贴板验证身份与 NodePos → 不符即换点重试**。Zoom −7 时四枚远端任务块靠三点线性拟合 (s=0.148) 精确定位。
- **微移协议**：选中后 `computer.key({text:"Right", repeat:N})`（16 图单位/次，zoom 无关），N=Δ/16 预计算；移动后单节点 Ctrl+C 读 NodePosX/Y 复验，分支完成后全量导出对账。
- **⚠️ 误删事故与恢复（最重要教训）**：`Ctrl+C` 的 event 策略存在竞态——偶发被图面板解析为**裸 C 键 = 环绕选中项创建 comment 并进入重命名**。竞态连锁：①重命名框劫持键盘焦点（后续方向键/Ctrl+A/Ctrl+C 全进文本框，剪贴板出现 7 字节 `"Comment"` 即诊断信号，Escape 恢复）；②本会话共产生 4 个杂散空 comment；③清理 comment 时 **Delete 打中非预期选区，误删 Task_154 + CBTService_FindStrafePos 服务**，且 Ctrl+S 曾把坏状态落盘一版。**恢复 = Ctrl+Z ×3**（撤销栈顺序：Comment_3 删除 ← Task_154/Service_47 删除 ← Comment_5 删除，最近的先回），复验 27/27 后重新保存（磁盘坏状态被覆盖）。**规程补充：任何 Delete 前必须先 Ctrl+C 剪贴板验证选中身份；结构性删除后立即全量导出；恢复后必须重新保存。**
- **剪贴板可能被其它应用覆写**（本会话被外部写入数学题解文本一次）——关键校验读数异常时先复测再下结论。
- **渲染位置 ≠ NodePos 直映**：合成体（装饰芯片堆叠加高度）与注释框（标题条）的视觉位置都有按节点类型不同的偏移，且选中态瓦片因 CachedDescription 刷新而显著变宽——**一切点击坐标以 PIL 扫描 + 身份验证为准，禁纯目测**。
- **comment 点击命中在 Zoom −3 才可靠**（标题条足够大）；Zoom −7 时盒太小点不中（连续 no-op）。空 comment 的内部点击不可靠，点标题条才有效。
- **残留（不阻塞，用户 5 秒手动清理）**：4 个空 comment 盒——Comment_0 (608,608) 原有 + Comment_3/4/5（bare-C 竞态产物，Zoom −3 下 Boris 图上部 (465..730, 185..290) 处可见两三个嵌套空盒，标题 "Comment"/"Commet"）。点标题条选中 → Delete 即可；MCP 删图节点无门（execute_tool_script 沙箱禁 import unreal，BlueprintTools.find_nodes 不索引 comment）。

## 四、下次会话待办（按序·更新）

1. ~~解锁 14 个 tag~~ ✅；~~AIC 接线~~ ✅；~~Boris 树布局重排~~ ✅（本节，27/27 已验证+已保存）。
2. **Crunch 树布局重排**（同 Boris 流程：缩放锚定平移 + PIL 密度定位 + Ctrl+C 身份验证 + key repeat 微移 + 全量对账；目标同为 128/320/512/896 四行）。
3. **Wraith 树布局重排**（同上）。
4. 请用户为三棵树手工拖 ROOT→根选择器连线（共 3 条）→ Save All → 设计文档 §9 验收（PIE 观察 Boss 开战）。
5. 手动清理：Boris 图 4 个空 comment 盒（见 §9 残留）；Boris AIC 的 OnPerceptionUpdated handler 写不存在的 Enemy 键（历史遗留）。
6. 出界项（设计文档 §10）：Wraith 弹体接线、Interruptible Window、GA 侧重构等，本轮不做。
