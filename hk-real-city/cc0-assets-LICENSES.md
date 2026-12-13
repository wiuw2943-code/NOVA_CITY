# CC0 模型精选 — 来源与许可证记录

下载日期：2026-12-13（Asia/Shanghai）。全部从作者官方站点免费下载，无付费、无登录（itch.io 免费版走官方 “No thanks, just take me to the downloads” 流程）。
精选目录总大小：44.80 MiB（46,979,457 B，含贴图/buffer/许可证文件），55 个模型文件（GLB/glTF），全部通过解析验证（GLB 头 `glTF` v2、glTF JSON、外部 buffer/贴图引用齐全）。tris 为 glTF accessor index count/3 估算。

结论：以下 9 个包在下载包内附许可证文件均明确 **CC0 1.0 Universal（Creative Commons Zero，公共领域）**：可个人/教育/商业使用，可修改，**不要求署名**（署名致谢可选）。每个子目录内保留了原包许可证文件原件。

## 包清单

| 包 | 官方来源 | 下载方式 | 原包大小 | SHA-256（原 zip） | 许可证出处 |
|---|---|---|---:|---|---|
| Kenney City Kit (Commercial) 2.1 | https://kenney.nl/assets/city-kit-commercial | kenney.nl 官方签名下载链接 | 4,096,974 B | `f8b09b081c2bb88bcc126e2dec1cb40fd0dad7e7e591b6c26aaefe96fb35276b` | 包内 `License.txt`：CC0；页面标注 “CC0 licensed” |
| Kenney City Kit (Suburban) 2.0 | https://kenney.nl/assets/city-kit-suburban | 同上 | 3,038,740 B | `5869c35cf30b1c87bdb2d197b6d325eebadd2ef08ea27f04797e8e08d77a9a39` | 同上 |
| Kenney Car Kit 3.1 | https://kenney.nl/assets/car-kit | 同上 | 4,814,237 B | `fac7dacac5c7874348cf19729af3ef205f3d366493edaf0a827d93f4fdf3d0c4` | 同上 |
| Kenney City Kit (Roads) 2.2 | https://kenney.nl/assets/city-kit-roads | 同上 | 2,852,289 B | `374a4552115cbd11b4ec5c930ee31a533562dc78a09af249a655d03f7ea3b959` | 同上 |
| Kenney Mini Characters 2.0 | https://kenney.nl/assets/mini-characters | 同上 | 4,024,187 B | `add348e98ab9e23d9973c4740ef2c5cceb229c742106aca2d56b30a8f1241bb7` | 同上 |
| KayKit City Builder Bits 1.0 | https://kaylousberg.itch.io/city-builder-bits ；官方 GitHub https://github.com/KayKit-Game-Assets/KayKit-City-Builder-Bits-1.0 | GitHub main 分支 zip | 958,876 B | `0d1a41ef653751fcd718a57531c29d600be61eb71700cb7f062f75cdea0d7e0b` | 包内 `LICENSE.txt`：CC0；itch 页 “Free for personal and commercial use, no attribution required. (CC0 Licensed)” |
| KayKit Adventurers Character Pack 1.0 | https://kaylousberg.itch.io/kaykit-adventurers ；官方 GitHub https://github.com/KayKit-Game-Assets/KayKit-Character-Pack-Adventures-1.0 | GitHub main 分支 zip | 6,141,833 B | `e19176d799036452bc783c00dd1036e158c66c5a43b7285ccbfea3466d6f57bf` | 包内 `LICENSE.txt`：CC0 |
| Quaternius Downtown City MegaKit（Standard 免费版） | https://quaternius.com/packs/downtowncitymegakit.html ；https://quaternius.itch.io/downtown-city-megakit | itch.io 免费下载（Standard.zip，付费 Source 版未下载） | 234,753,092 B | `5b1a945576d54cdbb4ccc9c3d52711e6d530da74c74c586407ecc28b165335da` | 包内 `License_Standard.txt`：CC0 1.0 Universal；官网包页 License 栏：CC0，“Free to use in personal, educational and commercial projects. (CC0 License)” |
| Quaternius Universal Base Characters（Standard 免费版） | https://quaternius.com/packs/universalbasecharacters.html ；https://quaternius.itch.io/universal-base-characters | itch.io 免费下载（Standard.zip） | 128,968,391 B | `fdbf1804c90dfc1ea03e992bff7da2dfd1a79318e13270a660180f9308455f40` | 包内 `License_Standard.txt`：CC0 1.0 Universal；官网包页同上 |

### Quaternius 许可证注意事项（重要）
Quaternius 官网现另有 “Quaternius Asset License (QAL) v1.0”（https://quaternius.com/license.html，标注更新于 2026-08-28）：允许免费用于个人/教育/商业游戏、无需署名，但**禁止把资产本身转售/再分发为资产包**，且保留所有权。本次下载的两个包，包页与包内 `License_Standard.txt` 均明确写 CC0 1.0。保守做法：把 Quaternius 模型当作可商用游戏素材使用没问题；不要把这些原始文件打包对外再分发/出售。若将来公开发布项目，保留本文件与各包许可证原件作为取得时条款证据。

### 未下载/失败项
- Quaternius Ultimate Animated Character Pack（https://quaternius.com/packs/ultimatedanimatedcharacter.html，包页标注 CC0，52 个带动画人物）：官方下载为 Google Drive 文件夹，本次下载时 Drive 返回 **“Quota exceeded”**，未能取得文件；未使用任何镜像/盗版站。以后 Drive 配额恢复可重试（Casual/Suit/Worker/Doctor 等现代 NPC 很适合）。
- 各包的付费 EXTRA/SOURCE 档（KayKit、Quaternius）均未下载，只取免费版。

### 对精选文件的修改
- Quaternius 贴图：原图多为 2048/4096 级，精选副本降采样到最长边 1024px 以控制体积（模型几何未改）。其余文件为原包字节原样复制。
- Quaternius Universal Base Characters 的 glTF 引用了 `T_Eye_Normal_png.png` / `T_Hair_1_Normal_png.png`，但包内实际文件名为 `T_Eye_Normal.png` / `T_Hair_1_Normal.png`（上游命名不一致）；精选目录按 glTF 引用名复制了对应贴图，引用已验证齐全。

## 精选清单（建筑 14 · 车辆 8 · 人物 6 · 街道/道具 27）

### 建筑
Kenney Commercial 5（building-a/b/e、skyscraper-a/c）+ Suburban 3（building-type-a/f/q）+ KayKit 3（building_A/D/G_withoutBase）+ Quaternius 3（Building_Small_1 / Medium_2_001 / Large_2，注意 Quaternius 建筑 tris 较高，18k–45k，适合近景地标；Kenney/KayKit 建筑约 0.4k–1.7k tris，适合批量铺城市）。

### 车辆
Kenney Car Kit 7（sedan、taxi、police、suv、van、truck、ambulance）+ KayKit car_hatchback 1。

### 人物（NPC，带动画验证）
- Kenney Mini Characters ×3（character-female-a、character-male-c、character-worker）：每人 **32 条动画**，含 idle (1.33s)、walk (0.67s)、sprint (0.5s)、jump、sit、drive、die、emote-yes/no 等。完整清单：static (0.1s), idle (1.33s), walk (0.67s), sprint (0.5s), jump (0.5s), fall (0.33s), crouch (0.17s), sit (0.17s), drive (0.17s), die (0.33s), pick-up (0.33s), emote-yes (0.67s), emote-no (0.67s), holding-right (0.17s), holding-left (0.17s), holding-both (0.17s), holding-right-shoot (0.2s), holding-left-shoot (0.2s), holding-both-shoot (0.2s), attack-melee-right (0.42s), attack-melee-left (0.42s), attack-kick-right (0.53s), attack-kick-left (0.53s), interact-right (0.67s), interact-left (0.67s), wheelchair-sit (0.17s), wheelchair-look-left (0.33s), wheelchair-look-right (0.33s), wheelchair-move-forward (0.5s), wheelchair-move-back (0.5s), wheelchair-move-left (0.5s), wheelchair-move-right (0.5s)
- KayKit Adventurers Knight ×1：**76 条动画**，含 Idle (1.07s)、Walking_A/B/C、Running_A/B、Jump_*、Sit_Chair/Floor_*、Cheer、Interact、PickUp、Hit_A/B、Death_A/B 等。完整清单：1H_Melee_Attack_Chop (1.07s), 1H_Melee_Attack_Slice_Diagonal (1s), 1H_Melee_Attack_Slice_Horizontal (1.07s), 1H_Melee_Attack_Stab (1.6s), 1H_Ranged_Aiming (1.07s), 1H_Ranged_Reload (1.17s), 1H_Ranged_Shoot (1.07s), 1H_Ranged_Shooting (1.6s), 2H_Melee_Attack_Chop (1.63s), 2H_Melee_Attack_Slice (1.1s), 2H_Melee_Attack_Spin (2.4s), 2H_Melee_Attack_Spinning (0.67s), 2H_Melee_Attack_Stab (1.6s), 2H_Melee_Idle (1.07s), 2H_Ranged_Aiming (1.6s), 2H_Ranged_Reload (1.6s), 2H_Ranged_Shoot (1.07s), 2H_Ranged_Shooting (1.07s), Block (1.07s), Block_Attack (1.07s), Block_Hit (1.07s), Blocking (1.07s), Cheer (1.67s), Death_A (0.8s), Death_A_Pose (0s), Death_B (2.63s), Death_B_Pose (0s), Dodge_Backward (0.4s), Dodge_Forward (0.4s), Dodge_Left (0.4s), Dodge_Right (0.4s), Dualwield_Melee_Attack_Chop (1.27s), Dualwield_Melee_Attack_Slice (1.17s), Dualwield_Melee_Attack_Stab (1.6s), Hit_A (0.67s), Hit_B (0.87s), Idle (1.07s), Interact (1.3s), Jump_Full_Long (2.33s), Jump_Full_Short (1.17s), Jump_Idle (1.07s), Jump_Land (0.67s), Jump_Start (0.6s), Lie_Down (3s), Lie_Idle (2.67s), Lie_Pose (0s), Lie_StandUp (2.33s), PickUp (1.3s), Running_A (0.8s), Running_B (1.07s), Running_Strafe_Left (0.8s), Running_Strafe_Right (0.8s), Sit_Chair_Down (0.8s), Sit_Chair_Idle (3.6s), Sit_Chair_Pose (0s), Sit_Chair_StandUp (0.8s), Sit_Floor_Down (1s), Sit_Floor_Idle (4s), Sit_Floor_Pose (0s), Sit_Floor_StandUp (1.13s), Spellcast_Long (2.53s), Spellcast_Raise (2.1s), Spellcast_Shoot (0.93s), Spellcasting (0.67s), T-Pose (0s), Throw (1.37s), Unarmed_Idle (1.07s), Unarmed_Melee_Attack_Kick (0.93s), Unarmed_Melee_Attack_Punch_A (1.47s), Unarmed_Melee_Attack_Punch_B (1.67s), Unarmed_Pose (0s), Use_Item (1.6s), Walking_A (1.07s), Walking_B (1.07s), Walking_Backwards (1.07s), Walking_C (1.6s)
- Quaternius Universal Base Characters ×2（Superhero_Female/Male_FullBody）：**有骨骼绑定（skin）但 glTF 内无动画轨道**（动画需另配 Universal Animation Library 或自行重定向）；约 14k–15k tris，适合做主角/近景 NPC 底模。不要误以为自带 Idle/Walk。

### 街道/道具
Kenney Roads（路灯×2、红绿灯、STOP 牌、路锥、垃圾箱、直路、斑马线路段）、Suburban（树×2、花坛、围栏）、Commercial（遮阳篷、遮阳伞）、KayKit（长椅、路灯、红绿灯、灌木、消防栓、垃圾桶、水塔）、Quaternius（隔离桩、花坛、空调外机、人行道、沥青地面、斑马线贴花）。

## 全部模型文件验证表

| 文件 | 大小 (模型+bin) | 约 tris | 动画 |
|---|---:|---:|---|
| `kaykit/adventurers/Knight.glb` | 3,659,532 B | 6,952 | 76 条 |
| `kaykit/city-builder-bits/bench.gltf` | 5,848 B | 44 | — |
| `kaykit/city-builder-bits/building_A_withoutBase.gltf` | 31,903 B | 435 | — |
| `kaykit/city-builder-bits/building_D_withoutBase.gltf` | 58,770 B | 848 | — |
| `kaykit/city-builder-bits/building_G_withoutBase.gltf` | 71,970 B | 1,053 | — |
| `kaykit/city-builder-bits/bush.gltf` | 6,078 B | 72 | — |
| `kaykit/city-builder-bits/car_hatchback.gltf` | 64,516 B | 1,194 | — |
| `kaykit/city-builder-bits/firehydrant.gltf` | 11,123 B | 180 | — |
| `kaykit/city-builder-bits/streetlight.gltf` | 10,203 B | 176 | — |
| `kaykit/city-builder-bits/trafficlight_A.gltf` | 33,743 B | 508 | — |
| `kaykit/city-builder-bits/trash_A.gltf` | 3,649 B | 18 | — |
| `kaykit/city-builder-bits/watertower.gltf` | 11,333 B | 146 | — |
| `kenney/car-kit/ambulance.glb` | 233,612 B | 2,804 | — |
| `kenney/car-kit/police.glb` | 195,336 B | 2,304 | — |
| `kenney/car-kit/sedan.glb` | 172,216 B | 2,032 | — |
| `kenney/car-kit/suv.glb` | 207,572 B | 2,474 | — |
| `kenney/car-kit/taxi.glb` | 175,608 B | 2,072 | — |
| `kenney/car-kit/truck.glb` | 176,360 B | 2,082 | — |
| `kenney/car-kit/van.glb` | 175,664 B | 2,082 | — |
| `kenney/city-kit-commercial/building-a.glb` | 108,936 B | 1,252 | — |
| `kenney/city-kit-commercial/building-b.glb` | 106,408 B | 1,276 | — |
| `kenney/city-kit-commercial/building-e.glb` | 128,208 B | 1,509 | — |
| `kenney/city-kit-commercial/building-skyscraper-a.glb` | 111,336 B | 1,292 | — |
| `kenney/city-kit-commercial/building-skyscraper-c.glb` | 149,524 B | 1,704 | — |
| `kenney/city-kit-commercial/detail-awning.glb` | 5,528 B | 40 | — |
| `kenney/city-kit-commercial/detail-parasol-a.glb` | 10,320 B | 96 | — |
| `kenney/city-kit-roads/construction-cone.glb` | 7,056 B | 66 | — |
| `kenney/city-kit-roads/dumpster.glb` | 24,400 B | 234 | — |
| `kenney/city-kit-roads/light-curved.glb` | 9,492 B | 92 | — |
| `kenney/city-kit-roads/light-square.glb` | 6,996 B | 60 | — |
| `kenney/city-kit-roads/road-crossing.glb` | 8,700 B | 104 | — |
| `kenney/city-kit-roads/road-sign-stop.glb` | 10,720 B | 104 | — |
| `kenney/city-kit-roads/road-straight.glb` | 5,248 B | 44 | — |
| `kenney/city-kit-roads/traffic-light.glb` | 20,344 B | 212 | — |
| `kenney/city-kit-suburban/building-type-a.glb` | 98,604 B | 1,174 | — |
| `kenney/city-kit-suburban/building-type-f.glb` | 138,536 B | 1,616 | — |
| `kenney/city-kit-suburban/building-type-q.glb` | 98,632 B | 1,140 | — |
| `kenney/city-kit-suburban/fence.glb` | 9,672 B | 88 | — |
| `kenney/city-kit-suburban/planter.glb` | 20,368 B | 204 | — |
| `kenney/city-kit-suburban/tree-large.glb` | 5,812 B | 42 | — |
| `kenney/city-kit-suburban/tree-small.glb` | 5,812 B | 42 | — |
| `kenney/mini-characters/character-female-a.glb` | 269,200 B | 924 | 32 条 |
| `kenney/mini-characters/character-male-c.glb` | 259,876 B | 837 | 32 条 |
| `kenney/mini-characters/character-worker.glb` | 260,236 B | 893 | 32 条 |
| `quaternius/downtown-city-megakit/Building_Large_2.gltf` | 3,368,108 B | 45,122 | — |
| `quaternius/downtown-city-megakit/Building_Medium_2_001.gltf` | 2,468,532 B | 25,612 | — |
| `quaternius/downtown-city-megakit/Building_Small_1.gltf` | 1,583,535 B | 18,344 | — |
| `quaternius/downtown-city-megakit/Decal_Crosswalk.gltf` | 2,003 B | 2 | — |
| `quaternius/downtown-city-megakit/Prop_ACUnit.gltf` | 8,632 B | 136 | — |
| `quaternius/downtown-city-megakit/Prop_Bollard.gltf` | 12,534 B | 190 | — |
| `quaternius/downtown-city-megakit/Prop_Planter_Single.gltf` | 13,560 B | 118 | — |
| `quaternius/downtown-city-megakit/Sidewalk_Straight_3m.gltf` | 6,882 B | 60 | — |
| `quaternius/downtown-city-megakit/Street_Asphalt_9x9.gltf` | 2,276 B | 2 | — |
| `quaternius/universal-base-characters/Superhero_Female_FullBody.gltf` | 1,022,464 B | 15,060 | — |
| `quaternius/universal-base-characters/Superhero_Male_FullBody.gltf` | 751,065 B | 14,318 | — |

## 使用提示（Godot）
- GLB 可直接拖入 Godot 4；glTF 需与同目录 `.bin` 和贴图一起保留（引用为相对路径，已验证齐全）。
- Kenney GLB 引用 `Textures/colormap.png`（每个 Kenney 子目录内已附）。
- 不同来源比例/朝向可能不一致，导入后需统一缩放与原点；KayKit 建筑为 withoutBase 版（无底座地块）。
- 可选署名示例：`Assets by Kenney (kenney.nl), Kay Lousberg (KayKit), Quaternius — CC0 1.0`（非强制）。
