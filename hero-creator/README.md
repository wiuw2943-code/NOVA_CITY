# 主角捏脸系统 Hero Creator

主人物可捏脸：程序化人物模型（无外部模型依赖，自有程序化资产，可自由商用/开源），
Godot 样例 UI 滑杆实时调节，预设保存/读取，导出普通 GLB（无 Draco，Godot 可直接导入）。
Blender 版与 Godot 版共用同一套预设 JSON 参数。

## 预览

- `preview.png`：四预设全身 + 脸部特写（默认 / 港风硬汉 / 清秀青年 / 长发浪子）
- `preview_full.png` / `preview_face.png`：Blender Cycles 渲染原图

## 参数（30 个）

| 分组 | 参数 |
|---|---|
| 体型 | 身高、体格/肩宽 |
| 脸型 | 头大小、脸宽、下颌宽、下巴长、颧骨/脸颊、额头 |
| 五官 | 眼睛大小、眼距、眼睛高低、瞳色、眉毛粗细、眉毛角度、鼻宽、鼻长/挺、嘴宽、嘴唇厚、微笑/严肃、耳朵大小 |
| 外观 | 肤色深浅、发型（短发/刺头/长发/寸头）、发色、发量、胡须、眼镜开关 |
| 服装 | 上衣（T恤/夹克/卫衣）、上衣颜色、裤子颜色、鞋子颜色 |

人物约 54–60 个部件（头/下颌/下巴/脸颊/耳/眼白/虹膜/瞳孔/眉/鼻/唇/发型/躯干/四肢/服装细节），
改参数即时重建，拖动旋转，自动旋转开关。

## Godot 样例（godot_sample/）

- `scripts/main.gd`：捏脸全部逻辑（构建人物、UI、预设、导出）
- `presets/*.json`：4 个内置预设（default / hard_man / clean_youth / long_hair）
- `tests/smoke.gd`：冒烟测试
- UI 操作：右侧滑杆捏脸；顶部按钮载入预设；输入预设名保存/读取到 `user://presets/`；
  随机捏脸 / 重置；「导出 GLB 模型」导出到 `user://hero_export.glb`

验证（Godot 4.8 headless，2026-12-13）：

```bash
G=~/workspace/tools/godot/Godot_v4.8-stable_linux.x86_64
P=godot_sample
timeout 60 $G --headless --path $P --import
timeout 60 $G --headless --path $P --check-only --script res://scripts/main.gd
timeout 90 $G --headless --path $P --script res://tests/smoke.gd   # 22 项 PASS
timeout 60 $G --headless --path $P --quit-after 120
```

冒烟覆盖：场景载入、人物部件数、换预设（寸头/胡须/下颌变宽）、改参数（眼睛放大/长发/眼镜）、
预设保存-读取往返、随机捏脸、GLB 导出（134,984 B，glTF 魔数）并回读生成场景（54 子节点）。

## Blender 版（blender/make_hero.py）

同一套预设 JSON 生成人物，逐预设导出 GLB 并渲染预览：

```bash
B=~/workspace/tools/blender-4.2.8-linux-x64/blender
"$B" -b --factory-startup --python blender/make_hero.py -- <hero_creator目录>
```

输出 `exports/hero_default.glb` / `hero_hard_man.glb` / `hero_clean_youth.glb` /
`hero_long_hair.glb` + `preview_full.png` + `preview_face.png`。

## 说明 / 限制

- 风格化低多边形程序化人物，不是写实扫描脸；捏脸靠几何参数（脸宽/下颌/下巴/五官位置大小），
  后续可接 CC0 人物（如 Quaternius/Kenney）做蒙皮版，或加骨骼动画。
- 导出 GLB 为静态模型（无骨骼动画）；接入游戏时可作主角外观，或再绑骨。
- headless 无画面验证 UI 布局，真机（Nova 7 Pro）触控/帧率待确认。
