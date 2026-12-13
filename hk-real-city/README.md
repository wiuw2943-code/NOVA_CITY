# 真实香港街区 + CC0 模型 + NPC 动画 + 车辆损坏（2026-12-13）

用户批准借用后实测完成，全部免费、无付费订阅/API。预览：`preview_combined.png`
（上：尖沙咀真实街区；下：车辆完好/中损/残骸）。

## 1. 真实香港街区（OSM 数据）

- 范围：尖沙咀 lat 22.292–22.302, lon 114.168–114.180（约 1236×1106 m，
  弥敦道/海港城/星光大道/尖沙咀东），Overpass API 单次请求成功。
- 要素：建筑 761、highway 1697、water 16、coastline 15；建模建筑 749 栋挤出
  （高度：height 标签 70 / levels×3.2m 395 / 确定性估算 239，最高 274m K11 Atelier）、
  道路 1128 条、海岸线拼陆地底板 + 维港海面。
- 产物：`hk_tsim_sha_tsui.glb` 1.48MB，32,226 tris，4 对象 8 材质（8 draw call 量级），
  普通 GLB 无 Draco，Y-up、1 单位=1 米，Godot 直接导入；`.blend` 同目录。
- 许可证：© OpenStreetMap contributors，ODbL，署名见 `ATTRIBUTION.md`。
  自写 Blender Python 生成，未复制 blosm/OSM2World 的 GPL 代码进 MIT 项目。
- 局限：平面地形、建筑直筒无窗户纹理、部分高度估算。

## 2. CC0 模型全套（`cc0_assets/`，55 精选，44.8MiB）

9 包全部官方免费、包内许可证 CC0 1.0 可商用：Kenney City Commercial/Suburban/
Car Kit/Roads/Mini Characters、KayKit City Builder Bits/Adventurers、
Quaternius Downtown City MegaKit/Universal Base Characters（itch 免费 Standard 版）。
清单与许可证记录：`cc0_assets/LICENSES.md`（含 Quaternius QAL 保守说明：
做游戏可用，不要把原始资产打包再分发）。

- 建筑 14、车辆 8（sedan/taxi/police/suv/van/truck/ambulance/hatchback）、
  街道道具 27（路灯/红绿灯/长椅/树/消防栓/垃圾箱/水塔/路锥等）。
- 人物 6：Kenney Mini ×3（每人 32 动画 idle/walk/sprint/jump/sit/drive/emote）、
  KayKit Knight（76 动画 Idle/Walking/Running/Jump/Sit/Cheer/Death）、
  Quaternius Superhero 男女 ×2（有骨骼无动画轨道，需另配动画，已标注）。
- 失败项：Quaternius Ultimate Animated Character（52 现代 NPC）官方 Google Drive
  配额超限未取得，未用镜像，配额恢复可重试。原 zip 在 hidden_files 可再精选。

## 3. 车辆损坏（`vehicle_damage/`）

自有程序化轿车三状态 GLB：完好 576 tris / 中损 3,876（车头凹陷 0.68m、车窗变暗、
轮胎歪斜、冒烟占位）/ 残骸 3,876（深压 1.05m、车厢压扁、烧焦黑、车轮脱落）。
`vehicle_damage.gd` 状态机 health 100：>60 完好 / 25–60 中损 / <25 残骸 / 0 爆炸占位，
`take_damage(amount, dir)` / `repair()`，冒烟 GPUParticles3D 开关。28 项断言全 PASS。

## 4. Godot 整合样例（`godot_sample/`）

Godot 4.8 GL Compatibility：尖沙咀 OSM 城市 + CC0 展示街（建筑 5/车辆 7/道具 8）+
NPC 4 人（walk/idle/Walking_A 播放中，来回巡逻）+ 损坏车（10 秒后循环撞击演示）。
headless 验证：`--import` exit 0、`--check-only` exit 0、smoke 29 项全 PASS、
主场景 `--quit-after 90` exit 0。性能（`godot_sample/perf_report.json`）：
总 73,861 tris（香港城市 32,226）、mesh 实例 113（draw call 估算）、
场景加载 129ms headless。真机帧率待 Nova 7 Pro 确认。

## 下一步可选

- 扩 OSM 范围到中环/维港两岸分区流式加载；建筑贴窗户纹理（CC0 立面）。
- Quaternius 52 NPC 配额恢复后补现代人物；Superhero 配动画重定向。
- 损坏系统接真实碰撞冲量与爆炸粒子；CC0 车辆套损坏变形。

## 5. 精细版（2026-12-13 凌晨，用户要求细节拉满 + LOD）

对比图 `preview_detailed_compare.png`（修改前/白天/弥敦道街景/夜晚）。
纹理全部自绘程序化（`textures/`，JPG+emissive PNG 共 672KB），无付费、无 Google 3D 地图数据。

- 建筑：6 种立面纹理（玻璃幕墙/深色幕墙/混凝土/暖色住宅/酒店/旧楼，含阳台空调机位）、
  窗户夜晚 emissive 亮灯、屋顶纹理+女儿墙、457 栋商铺裙楼带（藥房/茶餐廳/珠寶金行/
  找換店/酒店/商場招牌+雨棚+橱窗）、220 块竖式霓虹招牌（重慶大廈/海港城/彌敦道等）、
  屋顶设备 1496 件（空调箱/水塔/电梯房/天线）。
- 街道：道路沥青车道线纹理+人行道铺装、38 处斑马线、71 组红绿灯、543 盏路灯、
  980 棵行道树/公园树、220 长椅、220 垃圾箱、402 护柱、46 巴士站、海滨栏杆。
- 环境：地形起伏（北高南低）、九龙群山+港岛山脊背景、海面波纹纹理+静态波浪网格、
  天星小轮式渡轮×2、红帆舢舨、货柜船。
- LOD：LOD0=`hk_tsim_sha_tsui_lod0.glb` 232,725 tris/17.9MB（合并）；
  LOD1=`hk_tsim_sha_tsui_detailed.glb` 65,863 tris/5.0MB；
  细节层=`hk_detail_layer.glb` 166,862 tris/12.9MB；LOD2=原 `hk_tsim_sha_tsui.glb` 32,226 tris。
  城市本体 draw call 估算 LOD0 约 30（按材质合并）。
- Godot 样例升级：三层 LOD 距离自动切换（<1000/1000–1800/>1800m）、昼夜循环
  （太阳/环境/雾/夜晚 emissive 增强）、海面 shader 波光、弥敦道 24 辆车流（MultiMesh，
  香港靠左）、16 NPC 海滨长廊巡逻。性能见 `godot_sample/perf_report.json`。
- 局限：立面为程序化纹理非真实照片、部分建筑高度仍估算、真机帧率待 Nova 7 Pro 确认。
