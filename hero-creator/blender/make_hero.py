"""主角捏脸 Blender 版：与 Godot 样例共用同一套预设 JSON 参数。
用法: blender -b --factory-startup --python make_hero.py -- <hero_creator目录>
输出: exports/hero_<preset>.glb ×4 + preview_full.png + preview_face.png
坐标: Z 上，人物面朝 -Y（特征在 y 负侧），与 Godot 版 z 前对应 y=-z。
"""
import bpy, json, math, os, sys, colorsys
from mathutils import Vector

BASE = sys.argv[sys.argv.index("--") + 1]
PRESETS = ["default", "hard_man", "clean_youth", "long_hair"]

# 清场景
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene

_mat_cache = {}
def mat(name, rgb, rough=0.75):
    key = (name, tuple(round(c, 3) for c in rgb), rough)
    if key in _mat_cache:
        return _mat_cache[key]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (*[c ** 2.2 for c in rgb], 1.0)
    bsdf.inputs["Roughness"].default_value = rough
    _mat_cache[key] = m
    return m

def hsv(h, s, v):
    return colorsys.hsv_to_rgb(h % 1.0, s, v)

def lerp(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))

def darken(c, f=0.82):
    return tuple(v * f for v in c)

def add(root, kind, name, loc, scale, material, rot=(0, 0, 0)):
    """loc/scale 用 Godot 坐标 (x, 高, 前) 输入，内部转 Blender (x, -前, 高)。"""
    bloc = (loc[0], -loc[2], loc[1])
    bscale = (scale[0], scale[2], scale[1])
    if kind == "torus":
        bscale = (scale[0], scale[1], scale[2])
    brot = tuple(math.radians(r) for r in (rot[0], -rot[2], rot[1]))
    if kind == "capsule":
        # scale = (x半径, 半长, z半径)；圆柱 + 两端球，挂在子空物体上旋转
        grp = bpy.data.objects.new(name, None)
        scene.collection.objects.link(grp)
        grp.location = bloc
        grp.rotation_euler = brot
        grp.parent = root
        rx, half, rz = scale
        cyl_half = max(half - rx, 0.001)
        bpy.ops.mesh.primitive_cylinder_add(radius=1.0, depth=2.0, vertices=24,
                                            location=(0, 0, 0))
        cyl = bpy.context.active_object
        cyl.name = name + "_mid"
        cyl.scale = (rx, rz, cyl_half)
        parts = [cyl]
        for sgn in (-1, 1):
            bpy.ops.mesh.primitive_uv_sphere_add(radius=1.0, segments=24, ring_count=12,
                                                 location=(0, 0, sgn * cyl_half))
            cap = bpy.context.active_object
            cap.name = name + "_cap"
            cap.scale = (rx, rz, rx)
            parts.append(cap)
        for part in parts:
            if material:
                part.data.materials.append(material)
            for poly in part.data.polygons:
                poly.use_smooth = True
            part.parent = grp
        return grp
    if kind == "sphere":
        bpy.ops.mesh.primitive_uv_sphere_add(radius=1.0, location=bloc,
                                             segments=28, ring_count=16)
    elif kind == "box":
        bpy.ops.mesh.primitive_cube_add(size=1.0, location=bloc)
    elif kind == "cyl":
        bpy.ops.mesh.primitive_cylinder_add(radius=0.5, depth=1.0, location=bloc,
                                            vertices=24)
    elif kind == "cone":
        bpy.ops.mesh.primitive_cone_add(radius1=0.5, radius2=0.001, depth=1.0,
                                        location=bloc, vertices=16)
    elif kind == "torus":
        bpy.ops.mesh.primitive_torus_add(major_radius=0.92, minor_radius=0.08,
                                         location=bloc, major_segments=32,
                                         minor_segments=12)
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = bscale
    obj.rotation_euler = brot
    if material:
        obj.data.materials.append(material)
    for poly in obj.data.polygons:
        poly.use_smooth = True
    obj.parent = root
    return obj

def build_hero(p, root_name):
    root = bpy.data.objects.new(root_name, None)
    scene.collection.objects.link(root)
    g = lambda k, d=1.0: float(p.get(k, d))
    h, build = g("height"), g("build")
    skin = lerp((1.0, 0.86, 0.72), (0.42, 0.26, 0.17), g("skin_tone", 0.45))
    hair_c = hsv(g("hair_hue", 0.07), 0.62, 0.30)
    top_c = hsv(g("top_hue", 0.58), 0.52, 0.78)
    pants_c = hsv(g("pants_hue", 0.62), 0.42, 0.46)
    shoe_c = hsv(g("shoe_hue", 0.0), 0.55, 0.32)
    lip_c, white, dark = (0.72, 0.34, 0.32), (0.97, 0.97, 0.96), (0.08, 0.08, 0.10)
    skin_m, skin_d = mat("skin", skin, 0.62), mat("skin_dark", darken(skin, 0.87), 0.65)
    hair_m, top_m = mat("hair", hair_c, 0.85), mat("top", top_c, 0.8)
    pants_m, shoe_m = mat("pants", pants_c, 0.85), mat("shoe", shoe_c, 0.55)
    white_m, dark_m, lip_m = mat("white", white, 0.4), mat("dark", dark, 0.4), mat("lip", lip_c, 0.5)

    for side in (-1, 1):
        tag = "L" if side < 0 else "R"
        add(root, "capsule", "Thigh" + tag, (side * 0.105 * build, 0.63 * h, 0),
            (0.083 * build, 0.42 * h, 0.088 * build), pants_m)
        add(root, "capsule", "Shin" + tag, (side * 0.105 * build, 0.27 * h, 0),
            (0.068 * build, 0.38 * h, 0.073 * build), pants_m)
        add(root, "box", "Shoe" + tag, (side * 0.105 * build, 0.045, 0.045),
            (0.125, 0.09, 0.30), shoe_m)
        add(root, "box", "Sole" + tag, (side * 0.105 * build, 0.014, 0.045),
            (0.135, 0.028, 0.315), white_m)

    add(root, "sphere", "Hips", (0, 0.86 * h, 0),
        (0.20 * build, 0.14 * h, 0.145 * build), pants_m)
    add(root, "capsule", "Torso", (0, 1.16 * h, 0),
        (0.21 * build, 0.30 * h, 0.15 * build), top_m)
    add(root, "sphere", "Chest", (0, 1.30 * h, 0.01),
        (0.225 * build, 0.17 * h, 0.14 * build), top_m)
    top_style = int(p.get("top_style", 1))
    if top_style == 1:
        add(root, "box", "InnerShirt", (0, 1.20 * h, 0.145 * build),
            (0.135 * build, 0.36 * h, 0.04), white_m)
        add(root, "box", "Zipper", (0, 1.20 * h, 0.168 * build),
            (0.016, 0.36 * h, 0.012), mat("zip", (0.75, 0.78, 0.82), 0.35))
    elif top_style == 2:
        add(root, "sphere", "Hood", (0, 1.40 * h, -0.10),
            (0.15 * build, 0.13 * h, 0.11), mat("hood", darken(top_c, 0.88), 0.85))
        add(root, "box", "KangarooPocket", (0, 1.02 * h, 0.14 * build),
            (0.22 * build, 0.13 * h, 0.04), mat("pocket", darken(top_c, 0.9), 0.85))

    for side in (-1, 1):
        tag = "L" if side < 0 else "R"
        fore_m = top_m if top_style != 0 else skin_m
        add(root, "sphere", "Shoulder" + tag, (side * 0.24 * build, 1.36 * h, 0),
            (0.095 * build, 0.095, 0.095), top_m)
        add(root, "capsule", "UpperArm" + tag, (side * 0.285 * build, 1.18 * h, 0),
            (0.058 * build, 0.34 * h, 0.058 * build), top_m, (0, 0, side * 9))
        add(root, "capsule", "Forearm" + tag, (side * 0.325 * build, 0.90 * h, 0.015),
            (0.048 * build, 0.32 * h, 0.048 * build), fore_m, (-6, 0, side * 5))
        add(root, "sphere", "Hand" + tag, (side * 0.345 * build, 0.72 * h, 0.035),
            (0.052, 0.068, 0.052), skin_m)

    add(root, "cyl", "Neck", (0, 1.45 * h, 0), (0.11 * build, 0.13 * h, 0.11 * build), skin_d)

    hs, fw = g("head_size"), g("face_width")
    hc = (0.0, 1.615 * h, 0.0)
    hr = 0.148 * hs
    add(root, "sphere", "Head", hc, (hr * fw, hr * 1.14, hr * 0.96), skin_m)
    add(root, "sphere", "Forehead", (0, hc[1] + hr * 0.45, hr * 0.22),
        (hr * 0.72 * fw * g("forehead"), hr * 0.55, hr * 0.62), skin_m)
    add(root, "sphere", "Jaw", (0, hc[1] - hr * 0.62, hr * 0.16),
        (hr * 0.78 * g("jaw_width"), hr * 0.66 * g("chin"), hr * 0.78), skin_m)
    add(root, "sphere", "Chin", (0, hc[1] - hr * (0.92 + 0.28 * (g("chin") - 1.0)), hr * 0.38),
        (hr * 0.34 * g("jaw_width"), hr * 0.30, hr * 0.34), skin_m)
    for side in (-1, 1):
        ck = 0.25 + 0.75 * g("cheek", 0.4)
        add(root, "sphere", "Cheek", (side * hr * 0.58 * fw, hc[1] - hr * 0.18, hr * 0.48),
            (hr * 0.24 * ck, hr * 0.22 * ck, hr * 0.20 * ck), skin_m)
        add(root, "sphere", "Ear", (side * hr * 0.98 * fw, hc[1] - hr * 0.05, 0),
            (hr * 0.16 * g("ear_size"), hr * 0.30 * g("ear_size"),
             hr * 0.22 * g("ear_size")), skin_d)

    eye_y = hc[1] + hr * (0.10 + 0.35 * g("eye_height", 0.0))
    eye_x = hr * 0.38 * g("eye_spacing") * fw
    eye_z, es = hr * 0.88, g("eye_size")
    iris_m = mat("iris", hsv(g("eye_hue", 0.08), 0.72, 0.42), 0.3)
    for side in (-1, 1):
        tag = "L" if side < 0 else "R"
        add(root, "sphere", "EyeWhite" + tag, (side * eye_x, eye_y, eye_z),
            (hr * 0.20 * es, hr * 0.155 * es, hr * 0.08), white_m)
        add(root, "sphere", "Iris" + tag, (side * eye_x, eye_y, eye_z + hr * 0.06),
            (hr * 0.105 * es, hr * 0.105 * es, hr * 0.05), iris_m)
        add(root, "sphere", "Pupil" + tag, (side * eye_x, eye_y, eye_z + hr * 0.095),
            (hr * 0.05 * es, hr * 0.05 * es, hr * 0.03), dark_m)
        add(root, "box", "Brow" + tag, (side * eye_x, eye_y + hr * 0.30, eye_z + hr * 0.06),
            (hr * 0.34, hr * 0.055 * g("brow_thick"), hr * 0.07), hair_m,
            (0, side * -10, side * -22 * g("brow_angle", 0.1)))

    add(root, "box", "NoseBridge", (0, eye_y - hr * 0.26, hr * 0.90),
        (hr * 0.10 * g("nose_width"), hr * 0.34 * g("nose_length"), hr * 0.09),
        skin_d, (10, 0, 0))
    add(root, "sphere", "NoseTip",
        (0, eye_y - hr * (0.38 + 0.18 * g("nose_length")), hr * 1.0),
        (hr * 0.17 * g("nose_width"), hr * 0.14, hr * 0.16 * g("nose_length")), skin_m)

    mouth_y = hc[1] - hr * 0.68
    mw, smile = hr * 0.34 * g("mouth_width"), g("smile", 0.25)
    add(root, "sphere", "Lip", (0, mouth_y, hr * 0.90),
        (mw, hr * 0.07 * g("lip_thick"), hr * 0.07), lip_m)
    for side in (-1, 1):
        add(root, "sphere", "LipCorner",
            (side * mw * 0.95, mouth_y + smile * hr * 0.14, hr * 0.84),
            (hr * 0.09 * g("mouth_width"), hr * 0.05 * g("lip_thick"), hr * 0.06), lip_m)
    add(root, "sphere", "LowerLip", (0, mouth_y - hr * 0.10 * g("lip_thick"), hr * 0.88),
        (mw * 0.62, hr * 0.06 * g("lip_thick"), hr * 0.07),
        mat("lip_low", (0.80, 0.42, 0.40), 0.5))

    if g("beard", 0.0) > 0.04:
        bd = g("beard", 0.0)
        add(root, "sphere", "Beard", (0, hc[1] - hr * 0.82, hr * 0.28),
            (hr * 0.72 * g("jaw_width"), hr * (0.34 + 0.50 * bd), hr * 0.62),
            mat("beard", darken(hair_c, 0.92), 0.9))
        add(root, "sphere", "LipOverBeard", (0, mouth_y, hr * 0.97),
            (mw * 0.8, hr * 0.06 * g("lip_thick"), hr * 0.06), lip_m)

    if int(p.get("glasses", 0)) == 1:
        for side in (-1, 1):
            add(root, "torus", "GlassesLens", (side * eye_x, eye_y, eye_z + hr * 0.14),
                (hr * 0.26 * es, hr * 0.24 * es, hr * 0.035), dark_m, (90, 0, 0))
            add(root, "box", "GlassesArm",
                (side * (eye_x + hr * 0.30), eye_y + hr * 0.05, hr * 0.45),
                (hr * 0.05, hr * 0.05, hr * 0.85), dark_m)
        add(root, "box", "GlassesBridge", (0, eye_y + hr * 0.06, eye_z + hr * 0.14),
            (eye_x * 0.9, hr * 0.05, hr * 0.05), dark_m)

    hv = g("hair_volume")
    style = int(p.get("hair_style", 0))
    if style == 0:
        add(root, "sphere", "HairCap", (0, hc[1] + hr * 0.50, -hr * 0.20),
            (hr * 1.04 * fw * hv, hr * 0.92 * hv, hr * 1.02 * hv), hair_m)
        add(root, "box", "Fringe", (hr * 0.10, hc[1] + hr * 0.78, hr * 0.72),
            (hr * 1.35 * fw, hr * 0.34, hr * 0.30), hair_m, (14, 0, -6))
    elif style == 1:
        add(root, "sphere", "HairCap", (0, hc[1] + hr * 0.46, -hr * 0.14),
            (hr * 1.0 * fw, hr * 0.82 * hv, hr * 0.98), hair_m)
        for i in range(7):
            a = -0.9 + i * 0.3
            add(root, "cone", "HairSpike",
                (math.sin(a) * hr * 0.72 * fw,
                 hc[1] + hr * (1.18 + 0.18 * math.cos(a * 2)) * hv,
                 math.cos(a) * hr * 0.30 - hr * 0.12),
                (hr * 0.40, hr * 0.85 * hv, hr * 0.40), hair_m,
                (math.cos(a) * 18, 0, -math.sin(a) * 30))
    elif style == 2:
        add(root, "sphere", "HairCap", (0, hc[1] + hr * 0.52, -hr * 0.24),
            (hr * 1.08 * fw * hv, hr * 0.98 * hv, hr * 1.06 * hv), hair_m)
        add(root, "capsule", "HairBack", (0, hc[1] - hr * 1.15, -hr * 0.78),
            (hr * 0.78 * fw * hv, hr * 1.25, hr * 0.31), hair_m)
        for side in (-1, 1):
            add(root, "capsule", "HairSide",
                (side * hr * 0.95 * fw, hc[1] - hr * 0.95, hr * 0.05),
                (hr * 0.21 * hv, hr * 1.05, hr * 0.25), hair_m)
    else:
        add(root, "sphere", "HairBuzz", (0, hc[1] + hr * 0.30, -hr * 0.10),
            (hr * 1.01 * fw, hr * 0.94, hr * 0.99), hair_m)
    return root

# 建 4 个预设，逐个导出 GLB，再排成一排渲染
roots = []
exports_dir = os.path.join(BASE, "exports")
os.makedirs(exports_dir, exist_ok=True)
for name in PRESETS:
    with open(os.path.join(BASE, "godot_sample", "presets", name + ".json")) as f:
        params = json.load(f)
    root = build_hero(params, "Hero_" + name)
    bpy.ops.object.select_all(action="DESELECT")
    root.select_set(True)
    for child in root.children:
        child.select_set(True)
    bpy.context.view_layer.objects.active = root
    out = os.path.join(exports_dir, "hero_%s.glb" % name)
    bpy.ops.export_scene.gltf(filepath=out, export_format="GLB", use_selection=True)
    roots.append(root)
    print("EXPORTED", out, os.path.getsize(out))

for i, root in enumerate(roots):
    root.location.x = (i - 1.5) * 0.95

# 舞台 + 灯光 + 相机
bpy.ops.mesh.primitive_cylinder_add(radius=2.6, depth=0.08, location=(0, 0, -0.04))
stage = bpy.context.active_object
stage.name = "Stage"
stage.data.materials.append(mat("stage", (0.16, 0.19, 0.26), 0.55))

def look_at(obj, target):
    direction = Vector(target) - obj.location
    obj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()

sun_data = bpy.data.lights.new("Sun", "SUN")
sun_data.energy = 3.2
sun = bpy.data.objects.new("Sun", sun_data)
scene.collection.objects.link(sun)
sun.rotation_euler = (math.radians(52), math.radians(18), math.radians(-32))

fill_data = bpy.data.lights.new("Fill", "POINT")
fill_data.energy = 60
fill = bpy.data.objects.new("Fill", fill_data)
scene.collection.objects.link(fill)
fill.location = (-2.2, -3.0, 2.4)

world = bpy.data.worlds.new("World")
scene.world = world
world.use_nodes = True
world.node_tree.nodes["Background"].inputs[0].default_value = (0.09, 0.11, 0.16, 1)
world.node_tree.nodes["Background"].inputs[1].default_value = 0.7

cam_data = bpy.data.cameras.new("Cam")
cam = bpy.data.objects.new("Cam", cam_data)
scene.collection.objects.link(cam)
scene.camera = cam

scene.render.engine = "CYCLES"
scene.cycles.samples = 28
scene.cycles.use_denoising = False
scene.cycles.device = "CPU"
scene.render.resolution_percentage = 100

# 全身排排站
cam.location = (0, -4.6, 1.25)
cam_data.lens = 42
look_at(cam, (0, 0, 0.92))
scene.render.resolution_x = 1280
scene.render.resolution_y = 720
scene.render.filepath = os.path.join(BASE, "preview_full.png")
bpy.ops.render.render(write_still=True)
print("RENDERED preview_full.png")

# 脸部特写
cam.location = (0, -2.35, 1.62)
cam_data.lens = 58
look_at(cam, (0, 0, 1.58))
scene.render.resolution_x = 1280
scene.render.resolution_y = 520
scene.render.filepath = os.path.join(BASE, "preview_face.png")
bpy.ops.render.render(write_still=True)
print("RENDERED preview_face.png")
print("HERO_RESULT", json.dumps({"presets": PRESETS, "exports_dir": exports_dir}))
