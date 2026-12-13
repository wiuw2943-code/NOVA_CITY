# 尖沙咀真实街区 3D 模型 — 数据来源与署名

## 署名（必须保留）

**© OpenStreetMap contributors**

本模型由 OpenStreetMap 数据衍生。OpenStreetMap 数据以
[Open Database License (ODbL) 1.0](https://opendatacommons.org/licenses/odbl/1-0/)
发布：https://www.openstreetmap.org/copyright

在游戏内使用本模型时，请在鸣谢/关于页面保留「© OpenStreetMap contributors」
及 ODbL 说明。若再分发本模型所依据的衍生数据库（如建筑轮廓/道路数据本身），
须按 ODbL 以相同许可证提供。

## 数据来源

- 来源：OpenStreetMap，经 Overpass API 查询
  （`https://overpass-api.de/api/interpreter`，单次请求，带 User-Agent）
- 查询日期：2026-12-13
- bbox：lat 22.292–22.302, lon 114.168–114.180
  （尖沙咀：弥敦道 / 海港城 / 星光大道 / 尖沙咀东一带，约 1236 m × 1106 m）
- Overpass QL：

```overpassql
[out:json][timeout:90];
(
  way["building"](22.292,114.168,22.302,114.180);
  relation["building"](22.292,114.168,22.302,114.180);
  way["highway"](22.292,114.168,22.302,114.180);
  way["natural"="water"](22.292,114.168,22.302,114.180);
  way["natural"="coastline"](22.292,114.168,22.302,114.180);
  relation["natural"="water"](22.292,114.168,22.302,114.180);
);
out body geom;
```

- 原始要素：共 2489 个
  - 建筑：761（way 739 + relation 22）
  - 道路 highway：1697
  - 水体 natural=water：16（way 15 + relation 1）
  - 海岸线 natural=coastline：15

## 建模方法（自研代码，未复制任何 GPL 工具代码）

- 构建脚本为本项目自写的 Blender Python（挤出建筑、道路带状面、
  海岸线拼接陆地多边形、耳切三角化），未复制 blosm / OSM2World 等
  GPL 工具的代码；Blender 仅作为工具使用。
- 坐标：原点为 bbox 中心（22.297, 114.174），经纬度换算为本地米制；
  GLB 为 Y-up、1 单位 = 1 米，+X 向东、-Z 向北（Godot 坐标系）。
- 建筑高度：`height` 标签优先（70 栋）；其次 `building:levels` × 3.2 m
  （395 栋）；缺失时按占地面积 + 要素 ID 确定性种子估算 15–60 m
  （239 栋，大占地裙楼取低段）；博物馆/市政/车站类估 14–28 m（5 栋），
  `building=roof` 棚盖估 4.5 m（40 栋）。最高 274 m（K11 Atelier，height 标签）。
- 建筑实际挤出 749 个要素（面积 < 12 m² 的小棚/厕所等 8 个轮廓跳过）；
  relation 建筑的外环碎片已拼接（如美丽都大厦、港威商场）。
- 道路实际使用 1128 条 way / 3835 段：按类型定宽（primary 按 lanes×3.2 m
  钳制 6–17 m，secondary 9 m，tertiary 7.5 m，residential/unclassified 6 m，
  link 5 m，service 3.5 m，pedestrian 6 m，星光大道 11 m，footway 2.4 m）；
  跳过 569 条（steps/elevator、室内、隧道、layer<0、人行横道/人行道边线等）。
  高架（layer>0）按每层 +4 m 抬升。
- 陆地底板由海岸线拼接成岸线多边形（维港南岸 + 西岸），海面为南/西/东
  延伸的平面（z = -0.6 m），另含 14 个内陆水池/湖面。
- 地形为平面（无高程数据），建筑为直筒挤出（无 building:part 分段造型、
  无窗户/纹理），缺失高度为估算值，与真实高度可能有出入。

## 模型统计

| 项目 | 数值 |
|---|---|
| 文件 | `hk_tsim_sha_tsui.glb`（普通 GLB，无 Draco，Godot 可直接导入） |
| GLB 大小 | 1,481,788 字节（约 1.41 MiB） |
| .blend 大小 | 2,152,756 字节（约 2.05 MiB） |
| 预览图 | `preview_hk.png`，960×540，Cycles CPU 16 samples，684,010 字节 |
| 对象 | 4（Buildings_TsimShaTsui / Roads / Ground / Water） |
| 材质 / primitive | 8（建筑玻璃蓝/混凝土/暖色/屋顶、沥青、步行道、地面、海水） |
| 总三角面 | 32,226（建筑 24,023 + 道路 7,691 + 地面 277 + 水面 235） |
| GLB 顶点 | 53,401（按材质/法线拆分后） |
| 范围 | 陆地约 1236 m × 1005 m，最高建筑 274 m |

## 验证

- GLB 头解析：magic `glTF`、version 2、声明长度与文件大小一致，
  无 `extensionsUsed`（无 Draco），8 个 primitive 合计 32,226 tris。
- Blender 4.2.8 回读导入成功：4 个网格对象，合计 32,226 tris，
  与导出前一致。

## 许可证说明

- 地图数据：ODbL 1.0，© OpenStreetMap contributors（见上）。
- 本模型的建模脚本为项目自有代码，未包含第三方付费或无许可证素材，
  未包含任何纹理图片（纯色材质）。
