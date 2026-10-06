# ActionDemo 项目长期记忆

## GAS 表现 Cue 标签：必须在蓝图中手动指定，禁止在 C++ 构造函数里初始化

- **规则**：所有 GameplayCue 路由标签类配置（`HitReactCueTag` / `KnockupCueTag` / `KnockdownCueTag` / `DeathCueTag`，以及今后新增的同类"每角色类型一张 cue 资产"的标签），一律在角色蓝图（BP_BorisBoss、各敌人 BP、玩家 BP 等）中手动指定具体子标签；不要依赖 C++ 构造函数赋默认值。
- **原因**：Live Coding 不会对已存在的 CDO 重跑构造函数——ctor 里新加或修改的标签值对既有蓝图 CDO 静默缺失/保持旧值，只有关编辑器全量重编译并重启才会生效；蓝图里指定的值烧进资产，任何编译方式下都可靠。
- **已踩坑实例（2026-10-06）**：`DeathCueTag` 在 `CBossEnemy` 构造函数初始化，Live Coding 后 BP CDO 未拿到值 → Boss 死亡路由回退通用父标签 → 命中玩家死亡 Cue → 蒙太奇在 Boris 骨架上"成功播放"但零动作，Boss 死亡无任何表现。
- **关联陷阱**：骨架不匹配的蒙太奇，`PlayAnimMontage` 不会报错（正常返回正时长、日志无告警），只是不出动作。排查"没播动画"时先查 tag 路由对不对，再核对蒙太奇骨架与角色骨架是否一致。
