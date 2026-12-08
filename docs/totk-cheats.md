# TOTK 1.4.3 Mac 金手指 / Cheat runtime

本 fork 在原版设置菜单的「金手指」页提供可选功能，使用原有的中英文菜单和设置保存方式。玩法开关默认关闭；需要等级的 Buff 使用「关 / Lv.1 / Lv.2 / Lv.3」，按原版效果限制最高等级。

这些游戏逻辑补丁只支持经过指令校验的 **TOTK 1.4.3 Mac**。校验或安装不成功的功能显示为不可用，不会套用其他版本的地址。

## 功能分组

| 分组 | 功能 |
| --- | --- |
| 玩家 | 穿墙与速度、无限生命/耐力、快速蓄力/拉弓、箭矢追踪、暴击、大师之剑状态与恢复无冷却 |
| Buff | 移速、游泳、耐热、火焰防护、耐寒、电麻防护、攻击、防御、安静性、天气元素攻击、瘴气防护、滑落减轻、发光、攀瀑，以及隐匿和各类免疫 |
| 物品 | 自动/长按拾取、满堆叠时允许拾取、堆叠上限、多倍拾取、无限耐久/食物/箭矢/道具 |
| 敌人 | 一击必杀、杀戮光环、无仇恨（笨怪）、原版怪物血量显示 |
| 采集 | 自动破坏矿床、树木、可破坏岩壁和可破坏的箱/桶/罐；龙素材快速恢复 |
| 世界与其他 | 无限电池、无限左纳乌装置持续时间、神庙装置与蓝图解禁、究极手解限、蓝图无消耗 |
| 编辑器 | 玩家属性、物品与装备（含每把弓的射击参数）、实体 ESP |

自动拾取距离使用整数，默认采用原版范围，最大 100 米。普通满堆叠会阻止拾取，并使用当前生效的堆叠上限；启用「满堆叠时允许拾取」时继续走对应的原版拾取路径。剧情/事件物品（例如依盖队诱饵）不作为普通材料自动拾取。攻击动作中遵守原版交互限制，避免提前触发首次获得物品事件；对话或获得物品等阻塞弹窗出现后暂停，直到关闭后再等 3 秒恢复。

杀戮光环可分别选择敌人、动物和仅仇恨目标，范围、伤害和间隔独立设置；默认 25 米、1000 伤害、1 秒。自动破坏有独立的范围、间隔和目标类型，使用可破坏对象的原生伤害/破坏流程。

龙素材使用原版世界时钟，把采集冷却缩短至一个游戏内分钟，正常时钟下约 1 秒。大师之剑恢复无冷却通过原版到期恢复流程处理正在冷却的剑。

## 实体 ESP

- 默认优先使用已加载实体的位置和状态；地图层随当前场景自动切换。
- 神庙、地底树根等固定目标，在实体未加载时可结合原始放置数据和游戏进度显示。移动对象仍需要游戏实际加载实体。
- 全局显示距离最高 5000 米；每个监视项可开启「覆盖显示范围」并手动输入距离，关闭后继承全局值。
- 可选择连线、二维框和三维框，并按游戏呈现帧更新绘制。
- 宝箱可选择普通/隐藏类型，并在宝箱选项中开启内容显示：`宝箱(物品名称)`、`宝箱(物品名称x3)`。动态生成的宝箱使用加载实体的开启状态。
- 分类、名称、放置、隐藏条件关联和宝箱内容目录从使用者自己的原始游戏资源生成，仓库不保存生成的游戏目录。

## 源码组织

| 路径 | 职责 |
| --- | --- |
| `games/totk/runtime/common/` | 功能接口、设置保存、菜单、编辑器与 ESP 前端 |
| `games/totk/runtime/v143/` | 1.4.3 的原生函数、组件布局、指令校验与功能 hook |
| `games/totk/runtime/v143/cheats_runtime_v143.h` | 集中接入早期/晚期安装及玩家更新回调 |
| `games/totk/runtime/game_patches_v143.c` | 保留原版补丁入口和层级，接入版本专用功能 |
| `games/totk/scripts/make_esp_catalog.py` | 从本地原始 RomFS 生成 ESP 目录 |
| `games/totk/scripts/patch_sites.py` | 记录运行时占用的补丁位置，避免代码模组覆盖冲突 |
| `games/totk/tests/cheats/` | 原生 ARM64 功能与校验失败回归检查 |
| `games/totk/tests/pickup_assist/` | 拾取范围、容量、事件排除及弹窗暂停检查 |
| `games/totk/tests/settings_controller/` | 实际 AppKit 菜单、布局与控制器操作检查 |

新增游戏版本时，在独立版本目录实现并验证其地址和布局；通用接口与菜单继续留在 `common`。新增 hook 同时更新补丁位置登记与对应测试。不要提交提取出的程序、资源目录、密钥、存档或本地诊断产物。

## 验证

全仓库源码检查：

```sh
make check
```

Mac 上的菜单检查，不需要游戏资源：

```sh
python3.14 games/totk/tests/settings_controller/test.py
```

原生指令检查需要本地未改写、已解压的 1.4.3 主模块镜像：

```sh
python3.14 games/totk/tests/cheats/test.py --main-image /path/to/main.img
python3.14 games/totk/tests/pickup_assist/test.py --main-image /path/to/main.img
```

这些检查覆盖补丁安装、开关切换、原版路径保留及校验失败时不写入的行为。实际游戏验证使用存档副本，并通过已有的 game-slot 工具保证同一时间只有一个游戏实例。Mac 构建/实测与 iOS 构建是不同的验证项；此功能集没有 iOS 游戏实测声明。

## English overview

This fork adds optional cheats to the existing bilingual settings panel for the verified **TOTK 1.4.3 Mac** runtime. Gameplay toggles start disabled. It includes native tiered buffs, guarded auto pickup up to 100 m, Kill Aura, resource breaking, no enemy aggro, approximately one-second dragon material recharge, instant Master Sword recovery, player/inventory editors and entity ESP with inherited or per-entry ranges up to 5000 m.

ESP prefers loaded actors and their live state, with placement/progress support for fixed landmarks before their full actors load. It switches map layers automatically and can show ordinary/hidden chest types and chest contents. Catalogues are generated from the player's own game files during app builds and runtime updates.

Shared interfaces, settings and UI live in `runtime/common`; verified native layouts and hooks live in `runtime/v143`. The upstream patch entry point stays in place. Run `make check` and the targeted commands above before submitting changes. Native fixtures require a private original module image; live gameplay checks use copied saves and the existing single-instance game slot.
