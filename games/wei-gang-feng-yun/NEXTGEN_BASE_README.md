# NOVA NEXT-GEN 底子 (香港城市版)

建立日期: 2026-12-05
来源: CGTE 0.9.9.1 源码复制 (`~/workspace/nova_engine/` 原件未动)
备份: `~/workspace/backups/backup_2026-12-05_0252_before_cleanup.zip` + `~/workspace/nova_engine_source_backup_2026-12-05.zip`

## 用户决定 (2026-12-05)
保留一套底子: **留香港城市底子, 平地和对掏场删掉。**

## 本底子已删 (在副本里删, 原件在备份里)
- `World::buildFlat()` 平地测试世界 (World.cpp 约 143 行)
- `World::buildArena()` 中央对掏场 + `simpleHouse()` + `centralBuilding()`
- `World::build()` 改为只调用 `buildHongKong()`
- Engine 初始化/applyWorldMode 两处改为 `flatMode=false; arenaMode=false` (香港模式)
- World.h 里对应声明删除, arenaMode 默认改 false

## 验证
- `World.cpp` 用 g++ -std=c++17 -fsyntax-only 检查通过
- `Engine.cpp` 需要安卓 NDK 的 GLES3 头文件, 电脑上没法直接语法检查, 要等下次打包时用 NDK 编译验证 (如实说明, 没验过的别说验过)

## 还留着的平地残留 (下一步拆, 现在删会编不过)
- Crafting.h (合成/熔炉/附魔) — Engine.h 还引用它
- Voxel.h/.cpp (方块系统) — Engine/Renderer 还引用, 香港底子暂时用不上方块玩法, 但拆它要改 Engine/Renderer 多处
- Engine.cpp 里 flatMode/arenaMode 的分支判断还在 (现在永远走 false 分支 = 香港路径), 下一步清理时逐个删

## 原件在哪
- 原引擎: `~/workspace/nova_engine/` (7.4MB, 构建产物已移回收站, 30 天可恢复)
- 运动提取包: `~/workspace/engine_movement_extract/`
- 中编: `~/workspace/chinese_lang/`

## 2026-12-05 接线 (该接的都接了)
- NpcMind -> Ped.mind; hitPed 喂被打记忆, shoot() 喂枪声, updatePeds 每帧 update+decide, Flee 决定喂 fleeTimer
- WantedSystem -> Engine.wantedSys_; 目击才升星, updatePolice 脱离视线衰减 + 搜索最后已知位置, wanted_ 镜像 level 保存档兼容
- VehicleDamage -> Vehicle.dmg; 静态撞击和车撞车按碰撞法线选区 applyImpact, drive() 乘动力/抓地倍率并加转向跑偏
- 中编脚本桥原型: 解释器新增 前进/跳跃/位置 (重力 -22, 地面 y=0, 和 Physics.h 同参数), 示例 运动脚本示例.中文 跑通
- 验证: World.cpp 语法检查过, test_npc_vehicle 14 项过, 中编自测+运动脚本过; Engine.cpp 需 NDK 才能全编, 未验 (如实)

## 2026-12-05 03:06 引擎全编验证 (用户定顺序: 先验证 -> 碧湖 -> 体育中心)
- CMake + NDK r27c, arm64-v8a, android-24, Release: **全编通过**, libnova_engine.so 成功链接
- 仅 1 个既有警告: World.cpp sign lambda 未用参数 rotY (不是新代码的)
- NpcMind/WantedSystem/VehicleDamage/WheelPhysics 接线全部编过
- 下一步顺序 (用户定): 碧湖 -> 体育中心
