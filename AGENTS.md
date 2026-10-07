# ActionDemo 项目长期记忆

## 架构约定：coop = single 完整玩法 + 联机扩展（2026-10-07 重构确立）

- **继承链**：`ACGameMode`（single 基类，持有死亡/复活策略默认值 `SingleRespawnDelay`/`GetRespawnCountdown`/`RequestPlayerRespawn`）→ `ACMatchGameMode`（联机对局框架，覆盖为"死亡结算由对局接管"）→ `ACCoopMatchGameMode`（区域/编队/狂暴/检查点复活）/ `ACPvPMatchGameMode`。`BP_Gamemode`（single）图表刻意为空——single 玩法长在基类 + 角色层，联机只做扩展。
- **模式分支判据**：角色/UI 层一律 `UCGameFunctionLibrary::GetMatchMode / IsMultiplayerMatch`（GS 承载并复制），**禁止 `GetNetMode()==NM_Standalone`**——网络拓扑≠对局模式（listen server 上跑 coop 时 NM_Standalone 判据全错）。
- **复活原语唯一**：`ACPlayerCharacter::RespawnAtTransform`（清死亡状态 + init GE 重施 + 传送 + Revive cue）。入口策略在 GameMode：single=死亡 UI → `ACGameMode::RequestPlayerRespawn`（回出生点）；coop=全倒区域重置 → `ReviveDeadPlayersAt`（检查点）；PvP=不复活只判定。新增复活相关逻辑先改原语或 GameMode 策略，别在角色上加模式分支。
- **区域内容按需流送**（2026-10-07）：coop 区域的专属场景放进 `ACCoopRegion.RegionLevel` 指向的子关卡（**按世界坐标原地搭建**，与主关卡对位，加载恒等变换），全员进入开战区才全端加载、进入其他区域时卸载（`ACGameState::ReplicatedRegionIndex` 复制驱动 + `ApplyRegionStreaming` 各端自执行，实例名 `Region_N`）。区域间过渡地面、灯光、NavMeshBoundsVolume、PlayerStart、ACCoopRegion 标记本体必须留在 persistent 关卡。GameMode 不直接操作流送——只推 GS 索引 + 读 `IsRegionContentLoaded` 做开局门禁。

## Agent 执行环境：优先用 Git Bash，禁用 PowerShell

- **规则**：执行 shell 命令一律用 Git Bash（本环境默认 shell）；不要切 PowerShell（pwsh/powershell）跑构建、路径操作或脚本。
- **原因**：PowerShell 下路径转义、引号传递、退出码语义与 Git Bash 不一致，会出问题（用户明确要求，2026-10-07）。

## GAS 表现 Cue 标签：必须在蓝图中手动指定，禁止在 C++ 构造函数里初始化

- **规则**：所有 GameplayCue 路由标签类配置（`HitReactCueTag` / `KnockupCueTag` / `KnockdownCueTag` / `DeathCueTag`，以及今后新增的同类"每角色类型一张 cue 资产"的标签），一律在角色蓝图（BP_BorisBoss、各敌人 BP、玩家 BP 等）中手动指定具体子标签；不要依赖 C++ 构造函数赋默认值。
- **原因**：Live Coding 不会对已存在的 CDO 重跑构造函数——ctor 里新加或修改的标签值对既有蓝图 CDO 静默缺失/保持旧值，只有关编辑器全量重编译并重启才会生效；蓝图里指定的值烧进资产，任何编译方式下都可靠。
- **已踩坑实例（2026-10-06）**：`DeathCueTag` 在 `CBossEnemy` 构造函数初始化，Live Coding 后 BP CDO 未拿到值 → Boss 死亡路由回退通用父标签 → 命中玩家死亡 Cue → 蒙太奇在 Boris 骨架上"成功播放"但零动作，Boss 死亡无任何表现。
- **关联陷阱**：骨架不匹配的蒙太奇，`PlayAnimMontage` 不会报错（正常返回正时长、日志无告警），只是不出动作。排查"没播动画"时先查 tag 路由对不对，再核对蒙太奇骨架与角色骨架是否一致。

## UE MCP + PIE 自动化测试工作流（2026-10-07 实测有效）

- **MCP 端口**：UE5.8 内置 MCP 服务器端口 **8000**（`.mcp.json` 里 `http://127.0.0.1:8000/mcp`，启动日志 `Starting MCP server on port 8000`）。旧记的 1345 已过时。编辑器重启后 ZCode 的 MCP 客户端会话失效（`Unknown session id ... client should reinitialize`）且不会自动重连，可用 curl 直连 HTTP 握手替代（initialize → notifications/initialized → tools/call，会话存 `Mcp-Session-Id` 头）。
- **PIE 期间编辑器世界被锁**：`set_properties`/`set_actor_transform` 等对关卡内 Actor 的写操作会报 `module 'unreal' has no attribute 'InterchangeEditorScriptLibrary'`——真实原因是 "The Editor is currently in a play mode"，PIE 结束后重试即可成功。`AssetTools` 的查询类（is_dirty 等）在 PIE 期间也可能误报 "Asset does not exist"。`SceneTools.find_actors` 在 PIE 期间世界选择不稳定（有时返回编辑器世界内容），不要依赖它枚举 PIE Actor——从击杀日志/动画蓝图警告里抓实例名更可靠。
- **PIE 控制台命令执行路径**（`ActionDemo.KillBoss` 等调试命令）：游戏内 ` 键经合成事件打不开控制台；可靠路径 = **先 Shift+F1 释放鼠标捕获（PIE 启动默认 CapturePermanently，不释放则所有点击被游戏视口截走），再点 Output Log 底部 `Cmd` 框，event 策略键盘输入，回车**。Cmd 框的命令会路由到 PIE 世界。**PIE 里绝不要按 Esc**（会直接停止 PIE）。
- **Overlay 材质必须勾 Use with Skeletal Mesh**：`SetOverlayMaterial` 运行时套用不会触发 `bAutomaticallySetUsageInEditor` 补旗，缺旗时报 `missing usage flag SkeletalMesh! Default Material will be used in game`（表现静默退化为默认材质）。父材质勾一次，全部 MIC 继承。
- **GE 持续型 tag 的 Cue 事件**：GE 施加的 cue 走 `OnActive`/`WhileActive`/`OnRemove`，**不走 `OnExecute`**（那是伤害事件用的）；UGameplayCueNotify_Static 三者都可覆盖。另：GASToolsets 的 `FindCueNotifyAssets`/`GetCueInfo` 的 notify 扫描在本项目整体失效（对全部 cue 返回空/None），判断 cue 关联要以资产注册表 `GameplayCueName` 标签和 PIE 实测为准。
