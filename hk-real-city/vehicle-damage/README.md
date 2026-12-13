# 车辆损坏系统演示

一辆程序化低模轿车（复用 `open_world_assets/generators/gen_vehicle.py` 的 `build_car`，自有代码、无外部资产）
的三个损坏状态 + Godot 状态机脚本。全部免费、无付费 API。

## 文件

| 文件 | 说明 |
|---|---|
| `vehicle_intact.glb` | 完好：576 tris，44 KB |
| `vehicle_damaged.glb` | 中度损坏：车头凹陷（顶点位移+确定性抖动）、车窗变暗、车漆发暗、左前轮歪斜下沉、车身微倾、烟雾占位球 ×3；3876 tris，163 KB |
| `vehicle_wrecked.glb` | 重度：车头深压、车厢压扁歪斜、烧焦黑材质、左前轮脱落平躺车旁、其余轮歪斜、深色烟雾占位球 ×3；3876 tris，177 KB |
| `vehicle_damage.gd` | Godot 4 损坏状态机（`class_name VehicleDamage`） |
| `gen_vehicle_damage.py` | Blender 生成脚本（改参数后重跑即可） |
| `preview_damage.png` | 三状态对比渲染（左→右 完好/中损/重损） |
| `tests/` | headless smoke 测试（含 GLB/脚本副本，自包含） |

GLB 为普通 glTF Binary（无 Draco），车头朝 -Y（Blender）→ Godot 中朝 +Z，地面 z=0；
车轮为独立节点 `wheel_FL/FR/RL/RR`（+ `_hub`），可单独旋转/转向。

## 接入方式（Godot 4）

1. 车辆场景结构：
   ```
   Vehicle (CharacterBody3D / RigidBody3D)
   └─ Damage (Node3D, 挂 vehicle_damage.gd)
      ├─ Intact   (vehicle_intact.glb 实例)
      ├─ Damaged  (vehicle_damaged.glb 实例)
      ├─ Wrecked  (vehicle_wrecked.glb 实例)
      └─ Smoke    (GPUParticles3D, 放在引擎盖上方)
   ```
   节点名不同时改脚本的导出变量 `intact_path` 等。
2. 撞击时调用（伤害量按撞击速度自己算，例如 `speed * 1.5`）：
   ```gdscript
   $Damage.take_damage(amount, hit_direction)
   ```
3. 状态阈值：`health > 60` 完好，`25–60` 中损（冒烟 amount_ratio 0.45），
   `< 25` 重损（冒烟 1.0），`= 0` 爆炸占位（发 `exploded` 信号，残骸保留显示）。
   监听 `state_changed(new_state)` / `exploded` 接音效、粒子、冲击波。
   `repair()` 修车恢复。
4. GLB 里的 `smoke_placeholder_*` 是静态占位球；正式用 GPUParticles3D 时
   可在导入后隐藏/删除这三个节点，或直接留作低配冒烟。

## 重新生成 / 测试

```bash
blender -b --factory-startup --python gen_vehicle_damage.py   # 生成 3 GLB + 预览图
cd tests && godot --headless --path . --import
godot --headless --path . --script test_vehicle_damage.gd     # 28 项断言
```

## 许可证记录

- 基础车辆：本项目自有程序化生成器代码（`gen_vehicle.py`），无第三方模型/贴图。
- 损坏变形、材质、烟雾占位：本脚本程序化生成。
- 工具：Blender 4.2.8（GPL）、Godot 4.8（MIT），仅作生成/运行工具。
- 无付费服务、无外部资产，产物可自由用于本项目。
