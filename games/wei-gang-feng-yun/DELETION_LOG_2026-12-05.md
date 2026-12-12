# 删除日志 2026-12-05：移除 Minecraft 向功能（GTA 没有的功能）

用户原话（2026-12-05 11:01）：「这次游戏堪称重做，还有就把那些放置方块、那些 GTA 没有的功能全部删除了。」

范围：只改 `~/workspace/nova_nextgen_base/` 内文件；原始 `~/workspace/nova_engine/` 未触碰。
未打包 APK、未改存档版本号（仍为 19）、未动签名。

## 1. 删除的文件（文件级）

| 文件 | 说明 |
|---|---|
| `app/src/main/cpp/engine/Voxel.h` | 方块/体素系统头（BlockType、VoxelWorld、raycast、mesh） |
| `app/src/main/cpp/engine/Voxel.cpp` | 方块/体素系统实现（generate/flat/empty、get/set、buildMesh） |
| `app/src/main/cpp/engine/Crafting.h` | 合成/烧制/附魔/工具/XP 规则（header-only，含 INV_SIZE、kRecipes、kSmelts、Enchant、giveStarterKit） |

确认无 GTA 向依赖后删除：枪械走 `WDEFS`、仓库/背包走 `BagItem`、任务走 currency，均不依赖 Crafting/Voxel。

## 2. 清理的引用点（文件：位置/函数）

### 构建
- `app/src/main/cpp/CMakeLists.txt`：移除 `engine/Voxel.cpp` 源文件行。

### C++ 头
- `engine/Engine.h`：移除 `#include "Voxel.h"`、`#include "Crafting.h"`；移除 `voxel_`、`arenaVoxel_` 成员；移除 `selBlock_`、`blockInv_`、`chestInv_`、`curTool_`、`toolDur_`、`ench_`、`xp_`、`hunger_`、`bedX_/bedZ_/hasBed_`、`digFailT_`、`invInit_`；移除 `blockAt()/nearBlock()/digPower()` 声明；移除 `placeQueued_/digQueued_`；demoMode 注释改为 0 HK / 1 terrain。
- `engine/Renderer.h`：移除 `#include "Voxel.h"`；`RenderState` 移除 `voxel`、`arenaVoxel`、`flatMode` 字段；移除 `voxelBuf_/arenaVoxelBuf_` 缓冲成员与 `drawArenaVoxel()` 声明。
- `engine/World.h`：`flatMode` 注释更新（标志保留恒 false，见待裁决）。

### C++ 实现 `engine/Engine.cpp`
- `initGL()`：移除 arenaVoxel origin/generate 与 flat 体素地面出生，保留香港出生点。
- `resetPosition()`：移除 flat/床重生分支，保留香港出生点。
- `refreshGltfInstances()`：移除 flat 体素地面展示点，保留香港展示点。
- `applyWorldMode()`：移除体素世界生成与 flat 出生，保留香港世界重建。
- `setGameMode()`：移除 `hunger_=100`（饥饿已删）。
- 删除 `blockAt()/nearBlock()/digPower()` 三个函数定义。
- `action()`：删除 `placeBlock/digBlock/selBlock*/craft*/smelt*/enchant*/tool*/eat*/chestPut*/chestTake*/sleep` 全部分支；未知 action id 直接忽略（旧 UI 调用变 no-op，不崩）。GTA 向 action（door/car/loot/reload/swap/slot*/med/view/heal/repair/shop/resetPos/gyroCalib/mission）全部保留。
- `applySaveJsonNow()`：删除 xp/blockInv/chestInv/toolDur/ench/bedX 解析（含 parseInv 与 giveStarterKit 调用）；删除读档位置的 flat 体素地面高度修正。worldMode/gameMode 解析保留。
- `damagePlayer()`：删除保护附魔减伤行；保留 admin/创造无敌判断（模式保留，见待裁决）。
- `respawnClinic()`：删除饥饿恢复与 flat/床重生分支；保留对掏场分支（恒 false，见待裁决）与诊所重生。
- `hitMob()`：删除方块物品掉落（猪肉/牛肉/羊毛/腐肉/骨头）与 XP；保留击杀计数。Mob 本体保留（见待裁决）。
- `updateMobs()`：两处 `arenaVoxel_.groundHeightAt` 改为地面 0（该函数仅 flat 时运行，现恒不运行）。
- `shoot()`（军刀）：删除工具伤害与锋利附魔加成，保留基础伤害。
- `setDemoMode()`：mode 2（方块演示）强制回退 0；删除体素演示分支，保留地形演示（mode 1）。
- `demoGroundAt()`：删除体素地面分支。
- `demoStep()`：删除 demoMode 2 的挖/放方块分支，保留地形演示控制。
- `step()`：删除饥饿消耗块与 digFail 计时；删除驾驶时放置方块碰撞体；删除步行时放置方块碰撞体与整段 place/dig 逻辑（含工具耐久、掉落、XP）；删除体素水/梯子判定与游泳/爬梯分支（保留香港水域 `inWaterRect` 涉水）；重力与坠落伤害去掉体素水因子；保留 admin/创造飞行分支（见待裁决）。
- `frame()`：`RenderState` 不再赋值 voxel/arenaVoxel/flatMode。
- `stateJson()`：删除 selBlock/maxBuildH/hunger/xp/xpLevel/curTool/digFail/nearTable/nearFurnace/nearEnchant/nearBed/nearChest 与 blockInv/chestInv/toolDur/ench 数组；保留 worldMode/gameMode/flatMode 与全部 GTA 状态。
- `exportGameplayJson()`：删除 xp/bedX/bedZ/blockInv/chestInv/toolDur/ench；保留 worldMode/gameMode 与全部 GTA 导出（currency/kills/wanted/meds/equippedPrimary/missions/bagItems）。

### C++ 实现 `engine/Renderer.cpp`
- `initGL()/invalidateWorldBatches()/shutdown()`：删除 arenaVoxel 缓冲清理。
- `drawChunkDebug()`：删除体素地面高度分支。
- 删除 `drawArenaVoxel()` 整函数。
- `drawDemo()`：删除 demoMode 2 体素网格+高亮分支与 arena 调用，保留地形演示。
- `render()`：删除 `drawArenaVoxel` 调用；保留香港世界批渲染、glTF、车辆/行人/Mob/LAN 绘制。
- 圆角方块注释去掉体素字样（纯注释）。

### Java
- `SaveManager.java`：删除 `demoVoxel`、`xp`、`blockInv/chestInv/toolDur`、`enchJson`、`bedX/bedZ/hasBed` 字段及其 save()/applyJson() 读写；保留 `worldMode/gameMode/demoTerrain/chunkDebug` 与全部 GTA 存档字段。存档版本号不变（19）。
- `NativeBridge.java`：注释更新（方法签名不变，world/game mode 方法保留）。
- `MainActivity.java`：
  - 删除 hotbar 字段（hotbar/hotSlots/HOT_IDS/HOT_NAMES/lastDigToastMs）、`buildHotbar()/updateHotbar()` 整函数及调用、`onControlRaw` 中 hotbar 触控判定。
  - 删除放置/挖掘按钮（btnPlace/btnDig 的创建、触控分发、默认布局、布局编辑器 keys）；`getLayout()` 的旧布局清理名单加入 btnPlace/btnDig（旧存档布局自动剥离，不崩）。
  - 删除方块背包 UI：ITEM_NAMES/itemName/PLACEABLE/RECIPES/RECIPE_TABLE/SMELTS/ENCH_NAMES、`bagAction()`、`buildMinecraftBag()` 整函数及 `showBag()` 中的调用。GTA 背包（仓库网格、药品、丢弃、角色装备栏）完整保留。
  - 删除设置页「方块测试」勾选项（voxCb）及其监听与保存；保留「程序地形测试」「区块调试」。
  - HUD：去掉饥饿、经验等级、digFail 提示与 hotbar 刷新；保留生命/护甲/体力、背包格数、武器、任务、通缉星、比分。
  - 文案：主页副标题、加载提示、欢迎语、加载标题、地图/模式说明、联机说明去掉方块/合成/附魔/平地字样，改为香港开放世界向。模式选择器本体保留（见待裁决）。
  - `pushSettingsToNative()`：demoMode 计算去掉 demoVoxel（仅地形→1，否则 0）。
  - `pullNativeToSave()`：去掉 xp/blockInv/chestInv/toolDur/ench/bed 合并，保留 worldMode/gameMode 与 GTA 合并。
- `jni_main.cpp` / `native_main.cpp`：无体素专用入口，未改（nativeAction 透传，旧 id 在 Engine 侧忽略）。
- `Icons.java`：place/dig 图标绘制保留未动（按钮已删，图标成死代码，无害，见待裁决）。

### 保留未动的 GTA 向系统（确认）
开放世界步行/驾驶、枪械（WDEFS/弹药/配件）、车辆损伤 `VehicleDamage.h`、轮胎物理 `WheelPhysics.h`、NPC 心智 `NpcMind.h` 与通缉、行人/警察、任务、仓库/商店/药品、glTF 枪械模型、LAN 联机接口、地形演示与区块系统（`Terrain.h/.cpp`、`Chunk.h`）。

## 3. 存档容错改动（旧存档有已删字段时忽略不崩）

实查存档读写：Java `SaveManager`（JSONObject opt* 按键读取）+ C++ `Engine::applySaveJsonNow`（按 `"key"` 子串查找）+ `MainActivity.pullNativeToSave`（opt* 合并）。三处均为「按键查找、缺失用默认」的容错式解析，无严格 schema 校验。

改动后行为：
- C++ 读档：`xp/blockInv/chestInv/toolDur/ench/bedX/bedZ/selBlock` 等已删键永不查找 → 直接忽略；`worldMode/gameMode` 仍解析；其余 GTA 键（currency/kills/wanted/meds/attachments/missions/loadout/ownedVehicles/settings 等）解析不变。旧存档的 flat 坐标走香港 `findOpenPoint` 落点修正，不崩。
- Java 读档：已删键的 `optJSONArray/optInt/optDouble` 调用已移除 → JSONObject 中多余键被忽略；`save()` 不再写出已删键（新存档更小，旧存档覆盖保存后自动瘦身）。`saveVersion` 保持 19，未改版本号。
- Java 合并原生导出：原生 `exportGameplayJson` 不再输出已删键；`pullNativeToSave` 对应合并已移除，`opt*` 缺失走默认，不崩。
- 旧按钮布局：`buttonLayoutJson` 中的 btnPlace/btnDig 键在 `getLayout()` 被主动剥离并回写；布局编辑器 keys 已去掉两键。旧布局其余键不受影响。
- 旧设置 `demoVoxel=true`：Java 字段已删、推送时 demoMode 只看 demoTerrain → 回退香港/地形；C++ `setDemoMode(2)` 强制回退 0。双保险。
- 旧 UI 若再发 `placeBlock/digBlock/craft*/enchant*` 等 action：`Engine::action` 无匹配分支 → no-op。`stateJson` 不再含已删键，Java HUD 全部用 opt* 带默认读取，不崩。

## 4. 编译验证

- 命令：`cd ~/workspace/nova_nextgen_base/build_verify && cmake --build . -j4`（已有 CMakeCache：NDK r27c、arm64-v8a、Release）。
- 结果：**通过**（`[100%] Built target nova_engine`，`libnova_engine.so` 16M 重新链接）。
- 警告：**1 个**，即已知旧警告 `World.cpp:250 sign lambda 未用参数 rotY`，数量未变化，无新增警告，无错误。
- Java 侧无 Android 编译验证（本机仅做引用 grep 与结构检查；已确认无悬空字段/函数引用，`showBag/buildGrid` 等 GTA 背包路径完整）。

## 5. 作废的 host 测试（未改动，仅注明）

以下 `tools/` 测试引用已删的 Voxel/Crafting，按指示不改测试文件，现已作废（无法再编译运行，原始工程中仍可查）：
- `tools/test_craft_099.cpp`（合成/烧制/附魔）
- `tools/test_flat_099.cpp`（平地体素挖放）
- `tools/test_096.cpp`（含体素段；地形段仍有效但整文件依赖 Voxel.h）
- `tools/test_098.cpp`（含体素段）
- `tools/test_hotfix_0991.cpp`（含体素段）

其余测试（物理/车辆/NPC/导航/迁移脚本等）未动。

## 6. 待裁决清单（拿不准、未删，保留现状）

以下功能与方块建造无直接关系或属通用引擎/GTA 向，按指示未删，待裁决：

1. **创造/生存模式本体**（`gameMode` 字段、设置页选择器、创造无敌/飞行、创造仓库全武器、HUD 创造隐藏血条）：仅删了其中方块建造相关逻辑（无限方块、工具/附魔免费、饥饿随方块背包一并删除）。模式本身 GTA 没有对应物，但属模式开关而非建造逻辑，保留待裁决。
2. **世界模式本体**（`worldMode` 字段、设置页地图选择器、`World::arenaMode/flatMode` 标志恒 false、对掏场重生/边界/行人钳制分支、LAN 协议中的 worldMode/gameMode 字节）：NEXT-GEN 基线已是香港单图，标志恒 false、分支为死代码，但牵连重生/边界/联机协议，未整段删除，保留待裁决。
3. **Mob 生物**（`World::Mob` 猪/牛/羊/僵尸/骷髅、`Renderer::drawMob`、`Engine::updateMobs/hitMob`、枪械对 Mob 的 hitscan）：仅删了方块掉落与 XP、体素地面高度。动物可算 GTA 向、僵尸骷髅属 Minecraft 向，且仅 flat 时生成（现恒不生成），保留待裁决。
4. **程序地形演示 + 区块系统**（demoMode 1、`Terrain.h/.cpp`、`Chunk.h`、区块调试显示）：属通用引擎模块（GTA 也有地形/区块流式），非方块建造，保留。若要纯 GTA 可再裁决是否下线演示入口。
5. **方块风视觉**（方块比例角色 `Skeleton`、圆角方块渲染、STEP_H 注释中的体素字样）：纯美术风格，非放置方块功能，未动。
6. **Icons 的 place/dig 图标**：按钮已删，图标绘制成死代码，未动（删之无收益，留待顺手清理）。
7. **任务文案中的「对掏场」字样**（MainActivity MISSIONS、hudScore 默认地图名、Engine 任务坐标）：任务系统本身属 GTA 向，仅文案/坐标带旧地图名，未动（片 2-5 范围）。

## 7. 未做到的事

- 未打包 APK（按指示，片 2-5 之后由后续流程处理）。
- 未做真机运行验证（仅 NDK 增量编译通过 + 静态引用检查）。
- 待裁决清单 7 项未删（按指示列清单待裁决）。

## 8. 裁决执行记录（2026-12-05 11:21–11:26，用户裁决）

用户原话：「留着当测试地图吧，反正平时用不到。」「其他几个反正平时是看不到的，图标和任务文案改一个新的。」「对的，几个看不到的就留给测试版的再用吧，正式版用不到」「在里面故意设个 mod 文件夹，别人装 mod 可以调出这个实验模式，就可以调出这些隐藏代码」。

### 8.1 实验模式（mod 文件夹检测，正式/测试区分）

- 机制：`MainActivity.experimentMode()` 在首次调用时检测 App 外部文件目录
  `Android/data/com.nova.engine/files/mods/`（`getExternalFilesDir("mods")`，免 root 可放文件）。
  文件夹内存在 `experiment.txt` 或任意 `*.mod` 文件 → 实验模式开；否则正式版。
  只检测存在性，绝不读取/执行 mod 文件内容。结果缓存，改标记后重启游戏生效。
- 实验模式开时可见/可用：设置页地图选择器（平地测试/中央对掏场）、游戏模式选择器
  （创造/生存）、CGTE 引擎演示（程序地形测试、区块调试显示）；主页状态显示测试地图/模式名；
  `pushSettingsToNative` 按保存值下发 gameMode/demoMode。
- 正式版（无标记）：上述入口在设置页不显示；`pushSettingsToNative` 强制下发生存模式 +
  演示关 + 区块调试关（保存值不改写，装 mod 后恢复）；主页状态显示「香港 · 生存模式」。
- 第 1/2/3/4/5 项代码全部保留不删：创造/生存模式本体、世界模式/对掏场平地分支、Mob
  （本来就恒不生成，无需藏）、程序地形演示（入口按实验模式藏）、方块风视觉（纯美术，不藏）。
  `SaveManager.testMode` 字段仅留存档兼容，不作门控。
- MapView 大地图仍是对掏场测试图绘制（香港大地图早已退役），属测试地图内容，保留未改。

### 8.2 图标（第 6 项）

- 删：`Icons.java` 中 `button("place")`（方块+加号）、`button("dig")`（镐子）两段死绘制；
  全仓 grep 确认无调用方（按钮已于删除阶段移除，`Icons.button` 仅由现存按钮 id 驱动）。
- 补（同 100×100 画法）：`menu("net")` 地球+节点（主页「联机」按钮，原先落到默认青圆）；
  `menu("map")` 折叠地图+定位针（手机桌面「地图」App，替换 ◎ emoji，MainActivity 手机网格已接线）。

### 8.3 任务文案改香港地名（第 7 项，按原生坐标实查）

原生任务坐标（Engine.cpp）：m1 到达 (0,0)、m2 搜刮 3 个（kind=1，无坐标）、m3 到达 (0,42)。
地图坐标系原点为维港中央、X=0 为跨海大桥：(0,0)=大桥中央，(0,42)=大桥南半段（往中环方向），
出生点 (0,-42) 在桥北段。据此改名（坐标本身未动，黄点标记仍准）：

| 处 | 旧 | 新 |
|---|---|---|
| MISSIONS m1 | 冲到中央楼 / 跑到地图中央的楼（黄点） / 对掏场 | 冲到大桥中央 / 跑到维港跨海大桥中央（黄点） / 维港大桥 |
| MISSIONS m2 | 收集物资 / 搜刮任意 3 个物资 / 对掏场 | 收集物资（不变） / 香港 |
| MISSIONS m3 | 冲到对面基地 / 跑到对面 B 队基地（黄点） / 对掏场 | 穿过大桥到对岸 / 穿过维港大桥往中环方向（黄点） / 维港大桥 |
| hudScore 默认地图名 | 中央对掏场 | 香港 |
| World::MAP_NAME（stateJson 的 map 字段） | 中央对掏场 | 香港 |
| 设置页 NPC 开关文案 | 对掏靶子人/行人 | 行人/靶子人 |
| Engine.cpp 任务注释 | 0.9.8 arena missions… | HK missions（坐标说明） |

保留未改（实验模式下才可见的测试地图名）：设置页地图选择器「中央对掏场」按钮、主页状态实验分支、
MapView 测试图标题、代码注释。tools/test_098.cpp 中 MAP_NAME 断言随改名作废（该测试本已作废，见 §5）。

### 8.4 验证与备份

- NDK 增量全编通过（build_verify，1 个旧警告 World.cpp sign lambda 未用 rotY，无新增）。
- Java 侧：place/dig 引用 grep 为空；experimentMode 定义/调用齐全；三文件括号平衡检查通过；
  未做 Android 编译/真机验证（沿用既有做法）。
- 备份：`~/workspace/nova_nextgen_base_2026-12-05_slices2-5_r2.zip`（排除 build_verify）。
- 未打包 APK。
