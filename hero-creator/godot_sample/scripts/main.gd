extends Node3D
## 主角捏脸系统：程序化人物 + 参数滑杆 + 预设保存 + GLB 导出。
## 人物全部由基础几何体拼成（无外部模型依赖，CC0/自有程序化资产），
## 参数改动即时重建；导出走 Godot 内置 GLTFDocument，普通 GLB（无 Draco）。

const PARAM_DEFS := [
	# [key, 中文名, min, max, step, 分组]
	["height", "身高", 0.88, 1.12, 0.01, "体型"],
	["build", "体格/肩宽", 0.78, 1.35, 0.01, "体型"],
	["head_size", "头大小", 0.85, 1.2, 0.01, "脸型"],
	["face_width", "脸宽", 0.78, 1.28, 0.01, "脸型"],
	["jaw_width", "下颌宽", 0.68, 1.35, 0.01, "脸型"],
	["chin", "下巴长", 0.68, 1.45, 0.01, "脸型"],
	["cheek", "颧骨/脸颊", 0.0, 1.0, 0.01, "脸型"],
	["forehead", "额头", 0.78, 1.25, 0.01, "脸型"],
	["eye_size", "眼睛大小", 0.55, 1.7, 0.01, "五官"],
	["eye_spacing", "眼距", 0.68, 1.45, 0.01, "五官"],
	["eye_height", "眼睛高低", -0.6, 0.6, 0.01, "五官"],
	["eye_hue", "瞳色", 0.0, 1.0, 0.01, "五官"],
	["brow_thick", "眉毛粗细", 0.4, 2.2, 0.01, "五官"],
	["brow_angle", "眉毛角度", -1.0, 1.0, 0.01, "五官"],
	["nose_width", "鼻宽", 0.55, 1.7, 0.01, "五官"],
	["nose_length", "鼻长/挺", 0.55, 1.7, 0.01, "五官"],
	["mouth_width", "嘴宽", 0.55, 1.7, 0.01, "五官"],
	["lip_thick", "嘴唇厚", 0.4, 2.2, 0.01, "五官"],
	["smile", "微笑/严肃", -1.0, 1.0, 0.01, "五官"],
	["ear_size", "耳朵大小", 0.55, 1.7, 0.01, "五官"],
	["skin_tone", "肤色深浅", 0.0, 1.0, 0.01, "外观"],
	["hair_hue", "发色", 0.0, 1.0, 0.01, "外观"],
	["hair_volume", "发量/蓬松", 0.65, 1.5, 0.01, "外观"],
	["beard", "胡须", 0.0, 1.0, 0.01, "外观"],
	["top_hue", "上衣颜色", 0.0, 1.0, 0.01, "服装"],
	["pants_hue", "裤子颜色", 0.0, 1.0, 0.01, "服装"],
	["shoe_hue", "鞋子颜色", 0.0, 1.0, 0.01, "服装"],
]

const HAIR_STYLES := ["短发", "刺头", "长发", "寸头"]
const TOP_STYLES := ["T恤", "夹克", "卫衣"]
const BUILTIN_PRESETS := {
	"默认": "res://presets/default.json",
	"港风硬汉": "res://presets/hard_man.json",
	"清秀青年": "res://presets/clean_youth.json",
	"长发浪子": "res://presets/long_hair.json",
}

var params: Dictionary = {}
var hero: Node3D
var _mat_cache: Dictionary = {}
var _sliders: Dictionary = {}
var _value_labels: Dictionary = {}
var _hair_opt: OptionButton
var _top_opt: OptionButton
var _glasses_check: CheckBox
var _name_edit: LineEdit
var _status: Label
var _yaw: float = 0.35
var auto_rotate: bool = true


func _ready() -> void:
	_build_stage()
	hero = Node3D.new()
	hero.name = "Hero"
	add_child(hero)
	load_preset_from(BUILTIN_PRESETS["默认"])
	_build_ui()
	_sync_ui()


func _process(delta: float) -> void:
	if auto_rotate and hero:
		_yaw += delta * 0.35
		hero.rotation.y = _yaw


func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventMouseMotion and (event as InputEventMouseMotion).button_mask & MOUSE_BUTTON_MASK_LEFT:
		_yaw += (event as InputEventMouseMotion).relative.x * 0.01
		auto_rotate = false
		if hero:
			hero.rotation.y = _yaw


# ---------- 场景舞台 ----------
func _build_stage() -> void:
	var cam := Camera3D.new()
	cam.position = Vector3(0.0, 1.32, 3.35)
	cam.fov = 42.0
	add_child(cam)
	cam.look_at(Vector3(0.0, 0.95, 0.0), Vector3.UP)
	cam.current = true

	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-48.0, -32.0, 0.0)
	sun.light_energy = 1.25
	sun.shadow_enabled = true
	add_child(sun)

	var fill := OmniLight3D.new()
	fill.position = Vector3(-1.6, 1.8, 2.2)
	fill.light_energy = 0.55
	fill.omni_range = 7.0
	add_child(fill)

	var env := WorldEnvironment.new()
	var e := Environment.new()
	e.background_mode = Environment.BG_COLOR
	e.background_color = Color(0.09, 0.11, 0.16)
	e.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	e.ambient_light_color = Color(0.55, 0.62, 0.75)
	e.ambient_light_energy = 0.65
	env.environment = e
	add_child(env)

	# 展示台
	_add_part(self, "Stage", _cyl_mesh(1.05, 1.12), Vector3(0, -0.045, 0),
		Vector3(1, 0.09, 1), _mat(Color(0.16, 0.19, 0.26), 0.55))
	_add_part(self, "StageRing", _torus_mesh(0.96, 1.03), Vector3(0, 0.012, 0),
		Vector3(1, 0.35, 1), _mat(Color(0.25, 0.75, 0.95), 0.3))


# ---------- 材质 / 几何小工具 ----------
func _mat(c: Color, rough: float = 0.75) -> StandardMaterial3D:
	var key := "%s|%.2f" % [c.to_html(), rough]
	if _mat_cache.has(key):
		return _mat_cache[key]
	var m := StandardMaterial3D.new()
	m.albedo_color = c
	m.roughness = rough
	_mat_cache[key] = m
	return m


func _sphere_mesh() -> SphereMesh:
	var s := SphereMesh.new()
	s.radius = 1.0
	s.height = 2.0
	s.radial_segments = 28
	s.rings = 16
	return s


func _capsule_mesh() -> CapsuleMesh:
	var c := CapsuleMesh.new()
	c.radius = 0.5
	c.height = 2.0
	c.radial_segments = 20
	c.rings = 8
	return c


func _box_mesh() -> BoxMesh:
	var b := BoxMesh.new()
	b.size = Vector3.ONE
	return b


func _cyl_mesh(top_r: float = 0.5, bot_r: float = 0.5) -> CylinderMesh:
	var c := CylinderMesh.new()
	c.top_radius = top_r
	c.bottom_radius = bot_r
	c.height = 1.0
	c.radial_segments = 24
	return c


func _torus_mesh(inner: float, outer: float) -> TorusMesh:
	var t := TorusMesh.new()
	t.inner_radius = inner
	t.outer_radius = outer
	t.rings = 32
	t.ring_segments = 12
	return t


func _add_part(parent: Node, part_name: String, mesh: Mesh, pos: Vector3,
		scl: Vector3, mat: Material, rot_deg: Vector3 = Vector3.ZERO) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.name = part_name
	mi.mesh = mesh
	mi.position = pos
	mi.scale = scl
	mi.rotation_degrees = rot_deg
	mi.material_override = mat
	parent.add_child(mi)
	return mi


func _p(key: String) -> float:
	return float(params.get(key, 1.0))


# ---------- 人物构建 ----------
func rebuild() -> void:
	if hero == null:
		return
	for child in hero.get_children():
		hero.remove_child(child)
		child.free()
	_mat_cache.clear()

	var h := _p("height")
	var build := _p("build")
	var skin := Color(1.0, 0.86, 0.72).lerp(Color(0.42, 0.26, 0.17), _p("skin_tone"))
	var skin_dark := skin.darkened(0.13)
	var hair_c := Color.from_hsv(_p("hair_hue"), 0.62, 0.30)
	var top_c := Color.from_hsv(_p("top_hue"), 0.52, 0.78)
	var pants_c := Color.from_hsv(_p("pants_hue"), 0.42, 0.46)
	var shoe_c := Color.from_hsv(_p("shoe_hue"), 0.55, 0.32)
	var lip_c := Color(0.72, 0.34, 0.32)
	var white := Color(0.97, 0.97, 0.96)
	var dark := Color(0.08, 0.08, 0.10)

	var skin_m := _mat(skin, 0.62)
	var skin_d_m := _mat(skin_dark, 0.65)
	var hair_m := _mat(hair_c, 0.85)
	var top_m := _mat(top_c, 0.8)
	var pants_m := _mat(pants_c, 0.85)
	var shoe_m := _mat(shoe_c, 0.55)

	# ----- 腿 / 鞋 -----
	for side in [-1.0, 1.0]:
		var tag := "L" if side < 0.0 else "R"
		_add_part(hero, "Thigh" + tag, _capsule_mesh(),
			Vector3(side * 0.105 * build, 0.63 * h, 0),
			Vector3(0.165 * build, 0.21 * h, 0.175 * build), pants_m)
		_add_part(hero, "Shin" + tag, _capsule_mesh(),
			Vector3(side * 0.105 * build, 0.27 * h, 0),
			Vector3(0.135 * build, 0.19 * h, 0.145 * build), pants_m)
		_add_part(hero, "Pocket" + tag, _box_mesh(),
			Vector3(side * 0.145 * build, 0.79 * h, 0.075),
			Vector3(0.07, 0.1, 0.02), _mat(pants_c.darkened(0.18), 0.85))
		_add_part(hero, "Shoe" + tag, _box_mesh(),
			Vector3(side * 0.105 * build, 0.045, 0.045),
			Vector3(0.125, 0.09, 0.30), shoe_m)
		_add_part(hero, "Sole" + tag, _box_mesh(),
			Vector3(side * 0.105 * build, 0.014, 0.045),
			Vector3(0.135, 0.028, 0.315), _mat(white, 0.6))

	# ----- 躯干 / 服装 -----
	_add_part(hero, "Hips", _sphere_mesh(), Vector3(0, 0.86 * h, 0),
		Vector3(0.20 * build, 0.14 * h, 0.145 * build), pants_m)
	_add_part(hero, "Belt", _torus_mesh(0.155, 0.20), Vector3(0, 0.93 * h, 0),
		Vector3(build, 0.45, 0.78 * build), _mat(dark, 0.5))
	_add_part(hero, "Torso", _capsule_mesh(), Vector3(0, 1.16 * h, 0),
		Vector3(0.42 * build, 0.30 * h, 0.30 * build), top_m)
	_add_part(hero, "Chest", _sphere_mesh(), Vector3(0, 1.30 * h, 0.01),
		Vector3(0.225 * build, 0.17 * h, 0.14 * build), top_m)

	var top_style := int(params.get("top_style", 1))
	if top_style == 1:  # 夹克：内搭 + 拉链 + 领口
		_add_part(hero, "InnerShirt", _box_mesh(), Vector3(0, 1.20 * h, 0.145 * build),
			Vector3(0.135 * build, 0.36 * h, 0.04), _mat(white, 0.8))
		_add_part(hero, "Zipper", _box_mesh(), Vector3(0, 1.20 * h, 0.168 * build),
			Vector3(0.016, 0.36 * h, 0.012), _mat(Color(0.75, 0.78, 0.82), 0.35))
		_add_part(hero, "Collar", _torus_mesh(0.085, 0.125), Vector3(0, 1.42 * h, 0),
			Vector3(build, 0.5, 0.85 * build), _mat(top_c.darkened(0.2), 0.8))
	elif top_style == 2:  # 卫衣：帽子 + 袋鼠口袋 + 抽绳
		_add_part(hero, "Hood", _sphere_mesh(), Vector3(0, 1.40 * h, -0.10),
			Vector3(0.15 * build, 0.13 * h, 0.11), _mat(top_c.darkened(0.12), 0.85))
		_add_part(hero, "KangarooPocket", _box_mesh(), Vector3(0, 1.02 * h, 0.14 * build),
			Vector3(0.22 * build, 0.13 * h, 0.04), _mat(top_c.darkened(0.1), 0.85))
		for side in [-1.0, 1.0]:
			_add_part(hero, "Drawstring", _cyl_mesh(0.008, 0.008),
				Vector3(side * 0.045, 1.30 * h, 0.155 * build),
				Vector3(1, 0.13 * h, 1), _mat(white, 0.7), Vector3(8, 0, side * 6))

	# ----- 手臂 -----
	for side in [-1.0, 1.0]:
		var tag := "L" if side < 0.0 else "R"
		var sleeve_m: Material = top_m
		var forearm_m: Material = top_m if top_style != 0 else skin_m
		_add_part(hero, "Shoulder" + tag, _sphere_mesh(),
			Vector3(side * 0.24 * build, 1.36 * h, 0),
			Vector3(0.095 * build, 0.095, 0.095), sleeve_m)
		_add_part(hero, "UpperArm" + tag, _capsule_mesh(),
			Vector3(side * 0.285 * build, 1.18 * h, 0),
			Vector3(0.115 * build, 0.17 * h, 0.115 * build), sleeve_m,
			Vector3(0, 0, side * 9.0))
		_add_part(hero, "Forearm" + tag, _capsule_mesh(),
			Vector3(side * 0.325 * build, 0.90 * h, 0.015),
			Vector3(0.095 * build, 0.16 * h, 0.095 * build), forearm_m,
			Vector3(-6, 0, side * 5.0))
		_add_part(hero, "Hand" + tag, _sphere_mesh(),
			Vector3(side * 0.345 * build, 0.72 * h, 0.035),
			Vector3(0.052, 0.068, 0.052), skin_m)

	# ----- 脖子 / 头 -----
	_add_part(hero, "Neck", _cyl_mesh(0.052, 0.06), Vector3(0, 1.45 * h, 0),
		Vector3(build, 0.13 * h, build), skin_d_m)

	var hs := _p("head_size")
	var fw := _p("face_width")
	var head_c := Vector3(0, 1.615 * h, 0)
	var hr := 0.148 * hs
	_add_part(hero, "Head", _sphere_mesh(), head_c,
		Vector3(hr * fw, hr * 1.14, hr * 0.96), skin_m)
	_add_part(hero, "Forehead", _sphere_mesh(),
		head_c + Vector3(0, hr * 0.45, hr * 0.22),
		Vector3(hr * 0.72 * fw * _p("forehead"), hr * 0.55, hr * 0.62), skin_m)
	# 下颌 + 下巴（捏脸核心：宽度/长度独立）
	_add_part(hero, "Jaw", _sphere_mesh(),
		head_c + Vector3(0, -hr * 0.62, hr * 0.16),
		Vector3(hr * 0.78 * _p("jaw_width"), hr * 0.66 * _p("chin"), hr * 0.78), skin_m)
	_add_part(hero, "Chin", _sphere_mesh(),
		head_c + Vector3(0, -hr * (0.92 + 0.28 * (_p("chin") - 1.0)), hr * 0.38),
		Vector3(hr * 0.34 * _p("jaw_width"), hr * 0.30, hr * 0.34), skin_m)
	# 脸颊/颧骨
	for side in [-1.0, 1.0]:
		var ck := 0.25 + 0.75 * _p("cheek")
		_add_part(hero, "Cheek", _sphere_mesh(),
			head_c + Vector3(side * hr * 0.58 * fw, -hr * 0.18, hr * 0.48),
			Vector3(hr * 0.24 * ck, hr * 0.22 * ck, hr * 0.20 * ck), skin_m)
		# 耳朵
		_add_part(hero, "Ear", _sphere_mesh(),
			head_c + Vector3(side * hr * 0.98 * fw, -hr * 0.05, 0),
			Vector3(hr * 0.16 * _p("ear_size"), hr * 0.30 * _p("ear_size"),
				hr * 0.22 * _p("ear_size")), skin_d_m)

	# ----- 五官 -----
	var eye_y := head_c.y + hr * (0.10 + 0.35 * _p("eye_height"))
	var eye_x := hr * 0.38 * _p("eye_spacing") * fw
	var eye_z := hr * 0.88
	var es := _p("eye_size")
	for side in [-1.0, 1.0]:
		var tag := "L" if side < 0.0 else "R"
		_add_part(hero, "EyeWhite" + tag, _sphere_mesh(),
			Vector3(side * eye_x, eye_y, eye_z),
			Vector3(hr * 0.20 * es, hr * 0.155 * es, hr * 0.08), _mat(white, 0.35))
		_add_part(hero, "Iris" + tag, _sphere_mesh(),
			Vector3(side * eye_x, eye_y, eye_z + hr * 0.06),
			Vector3(hr * 0.105 * es, hr * 0.105 * es, hr * 0.05),
			_mat(Color.from_hsv(_p("eye_hue"), 0.72, 0.42), 0.3))
		_add_part(hero, "Pupil" + tag, _sphere_mesh(),
			Vector3(side * eye_x, eye_y, eye_z + hr * 0.095),
			Vector3(hr * 0.05 * es, hr * 0.05 * es, hr * 0.03), _mat(dark, 0.3))
		_add_part(hero, "EyeShine" + tag, _sphere_mesh(),
			Vector3(side * eye_x + hr * 0.035, eye_y + hr * 0.045, eye_z + hr * 0.13),
			Vector3(hr * 0.022, hr * 0.022, hr * 0.015), _mat(white, 0.2))
		# 眉毛：粗细 + 角度（内高外低=严肃）
		_add_part(hero, "Brow" + tag, _box_mesh(),
			Vector3(side * eye_x, eye_y + hr * 0.30, eye_z + hr * 0.06),
			Vector3(hr * 0.34, hr * 0.055 * _p("brow_thick"), hr * 0.07),
			hair_m, Vector3(0, side * -10.0, side * -22.0 * _p("brow_angle")))

	# 鼻子：宽/长独立
	_add_part(hero, "NoseBridge", _box_mesh(),
		Vector3(0, eye_y - hr * 0.26, hr * 0.90),
		Vector3(hr * 0.10 * _p("nose_width"), hr * 0.34 * _p("nose_length"), hr * 0.09),
		skin_d_m, Vector3(10, 0, 0))
	_add_part(hero, "NoseTip", _sphere_mesh(),
		Vector3(0, eye_y - hr * (0.38 + 0.18 * _p("nose_length")), hr * 1.0),
		Vector3(hr * 0.17 * _p("nose_width"), hr * 0.14, hr * 0.16 * _p("nose_length")),
		skin_m)
	for side in [-1.0, 1.0]:
		_add_part(hero, "Nostril", _sphere_mesh(),
			Vector3(side * hr * 0.10 * _p("nose_width"),
				eye_y - hr * (0.46 + 0.18 * _p("nose_length")), hr * 1.02),
			Vector3(hr * 0.045, hr * 0.035, hr * 0.04), _mat(dark, 0.7))

	# 嘴：宽/唇厚/微笑弧度（三段拼弧）
	var mouth_y := head_c.y - hr * 0.68
	var mw := hr * 0.34 * _p("mouth_width")
	var smile := _p("smile")
	_add_part(hero, "Lip", _sphere_mesh(), Vector3(0, mouth_y, hr * 0.90),
		Vector3(mw, hr * 0.07 * _p("lip_thick"), hr * 0.07), _mat(lip_c, 0.5))
	for side in [-1.0, 1.0]:
		_add_part(hero, "LipCorner", _sphere_mesh(),
			Vector3(side * mw * 0.95, mouth_y + smile * hr * 0.14, hr * 0.84),
			Vector3(hr * 0.09 * _p("mouth_width"), hr * 0.05 * _p("lip_thick"), hr * 0.06),
			_mat(lip_c, 0.5))
	_add_part(hero, "LowerLip", _sphere_mesh(),
		Vector3(0, mouth_y - hr * 0.10 * _p("lip_thick"), hr * 0.88),
		Vector3(mw * 0.62, hr * 0.06 * _p("lip_thick"), hr * 0.07),
		_mat(lip_c.lightened(0.12), 0.5))

	# 胡须
	if _p("beard") > 0.04:
		var bd := _p("beard")
		_add_part(hero, "Beard", _sphere_mesh(),
			head_c + Vector3(0, -hr * 0.82, hr * 0.28),
			Vector3(hr * 0.72 * _p("jaw_width"), hr * (0.34 + 0.50 * bd), hr * 0.62),
			_mat(hair_c.darkened(0.08), 0.9))
		# 把嘴唇重新压在胡须前面
		_add_part(hero, "LipOverBeard", _sphere_mesh(),
			Vector3(0, mouth_y, hr * 0.97),
			Vector3(mw * 0.8, hr * 0.06 * _p("lip_thick"), hr * 0.06), _mat(lip_c, 0.5))

	# 眼镜
	if int(params.get("glasses", 0)) == 1:
		for side in [-1.0, 1.0]:
			_add_part(hero, "GlassesLens", _torus_mesh(hr * 0.225 * es, hr * 0.25 * es),
				Vector3(side * eye_x, eye_y, eye_z + hr * 0.14),
				Vector3(1.15, 1.0, 1.0), _mat(dark, 0.35), Vector3(90, 0, 0))
			_add_part(hero, "GlassesArm", _box_mesh(),
				Vector3(side * (eye_x + hr * 0.30), eye_y + hr * 0.05, hr * 0.45),
				Vector3(hr * 0.05, hr * 0.05, hr * 0.85), _mat(dark, 0.35))
		_add_part(hero, "GlassesBridge", _box_mesh(),
			Vector3(0, eye_y + hr * 0.06, eye_z + hr * 0.14),
			Vector3(eye_x * 0.9, hr * 0.05, hr * 0.05), _mat(dark, 0.35))

	# ----- 发型 -----
	var hv := _p("hair_volume")
	match int(params.get("hair_style", 0)):
		0:  # 短发：发帽 + 刘海
			_add_part(hero, "HairCap", _sphere_mesh(),
				head_c + Vector3(0, hr * 0.50, -hr * 0.20),
				Vector3(hr * 1.04 * fw * hv, hr * 0.92 * hv, hr * 1.02 * hv), hair_m)
			_add_part(hero, "Fringe", _box_mesh(),
				head_c + Vector3(hr * 0.10, hr * 0.78, hr * 0.72),
				Vector3(hr * 1.35 * fw, hr * 0.34, hr * 0.30), hair_m,
				Vector3(14, 0, -6))
		1:  # 刺头：发帽 + 尖刺
			_add_part(hero, "HairCap", _sphere_mesh(),
				head_c + Vector3(0, hr * 0.46, -hr * 0.14),
				Vector3(hr * 1.0 * fw, hr * 0.82 * hv, hr * 0.98), hair_m)
			for i in range(7):
				var a := -0.9 + float(i) * 0.3
				_add_part(hero, "HairSpike", _cyl_mesh(0.001, hr * 0.20),
					head_c + Vector3(sin(a) * hr * 0.72 * fw, hr * (1.18 + 0.18 * cos(a * 2.0)) * hv,
						cos(a) * hr * 0.30 - hr * 0.12),
					Vector3(1, hr * 0.85 * hv, 1), hair_m,
					Vector3(cos(a) * 18.0, 0, -sin(a) * 30.0))
		2:  # 长发：发帽 + 两侧/背后长发片
			_add_part(hero, "HairCap", _sphere_mesh(),
				head_c + Vector3(0, hr * 0.52, -hr * 0.24),
				Vector3(hr * 1.08 * fw * hv, hr * 0.98 * hv, hr * 1.06 * hv), hair_m)
			_add_part(hero, "HairBack", _capsule_mesh(),
				head_c + Vector3(0, -hr * 1.15, -hr * 0.78),
				Vector3(hr * 1.55 * fw * hv, hr * 1.25, hr * 0.62), hair_m)
			for side in [-1.0, 1.0]:
				_add_part(hero, "HairSide", _capsule_mesh(),
					head_c + Vector3(side * hr * 0.95 * fw, -hr * 0.95, hr * 0.05),
					Vector3(hr * 0.42 * hv, hr * 1.05, hr * 0.5), hair_m)
		3:  # 寸头：薄发帽
			_add_part(hero, "HairBuzz", _sphere_mesh(),
				head_c + Vector3(0, hr * 0.30, -hr * 0.10),
				Vector3(hr * 1.01 * fw, hr * 0.94, hr * 0.99), hair_m)


func part_count() -> int:
	return hero.get_child_count() if hero else 0


# ---------- 参数 / 预设 ----------
func apply_params(p: Dictionary) -> void:
	for k in p.keys():
		params[k] = p[k]
	rebuild()
	_sync_ui()


func load_preset_from(path: String) -> bool:
	if not FileAccess.file_exists(path):
		return false
	var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
	if typeof(parsed) != TYPE_DICTIONARY:
		return false
	apply_params(parsed)
	return true


func save_preset_to(path: String) -> bool:
	var dir := path.get_base_dir()
	if dir != "" and not DirAccess.dir_exists_absolute(dir):
		DirAccess.make_dir_recursive_absolute(dir)
	var f := FileAccess.open(path, FileAccess.WRITE)
	if f == null:
		return false
	f.store_string(JSON.stringify(params, "  "))
	f.close()
	return true


func randomize_params() -> void:
	var rng := RandomNumberGenerator.new()
	rng.randomize()
	for def in PARAM_DEFS:
		params[def[0]] = rng.randf_range(float(def[2]), float(def[3]))
	params["hair_style"] = rng.randi_range(0, HAIR_STYLES.size() - 1)
	params["top_style"] = rng.randi_range(0, TOP_STYLES.size() - 1)
	params["glasses"] = rng.randi_range(0, 1)
	rebuild()
	_sync_ui()


# ---------- 导出 GLB ----------
func export_glb(path: String) -> Error:
	if hero == null:
		return ERR_UNCONFIGURED
	var saved_yaw := hero.rotation.y
	hero.rotation.y = 0.0
	var doc := GLTFDocument.new()
	var state := GLTFState.new()
	var err := doc.append_from_scene(hero, state)
	if err == OK:
		err = doc.write_to_filesystem(state, path)
	hero.rotation.y = saved_yaw
	return err


# ---------- UI ----------
func _build_ui() -> void:
	var layer := CanvasLayer.new()
	add_child(layer)

	var hint := Label.new()
	hint.text = "主角捏脸 · 拖动旋转 · 右侧滑杆调节"
	hint.position = Vector2(18, 14)
	hint.add_theme_font_size_override("font_size", 22)
	layer.add_child(hint)

	var panel := PanelContainer.new()
	panel.set_anchors_preset(Control.PRESET_RIGHT_WIDE)
	panel.offset_left = -372
	panel.offset_top = 10
	panel.offset_right = -10
	panel.offset_bottom = -10
	layer.add_child(panel)

	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	panel.add_child(scroll)

	var vbox := VBoxContainer.new()
	vbox.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	vbox.add_theme_constant_override("separation", 6)
	scroll.add_child(vbox)

	var title := Label.new()
	title.text = "捏脸参数"
	title.add_theme_font_size_override("font_size", 24)
	vbox.add_child(title)

	# 内置预设
	var preset_row := HBoxContainer.new()
	vbox.add_child(preset_row)
	for preset_name in BUILTIN_PRESETS.keys():
		var b := Button.new()
		b.text = preset_name
		b.pressed.connect(func() -> void:
			load_preset_from(BUILTIN_PRESETS[preset_name])
			_set_status("已载入预设：" + preset_name))
		preset_row.add_child(b)

	# 发型 / 上衣 / 眼镜
	_hair_opt = _add_option(vbox, "发型", HAIR_STYLES, func(i: int) -> void:
		params["hair_style"] = i
		rebuild())
	_top_opt = _add_option(vbox, "上衣", TOP_STYLES, func(i: int) -> void:
		params["top_style"] = i
		rebuild())
	_glasses_check = CheckBox.new()
	_glasses_check.text = "戴眼镜"
	_glasses_check.toggled.connect(func(on: bool) -> void:
		params["glasses"] = 1 if on else 0
		rebuild())
	vbox.add_child(_glasses_check)

	# 滑杆（按分组）
	var last_section := ""
	for def in PARAM_DEFS:
		if def[5] != last_section:
			last_section = def[5]
			var sec := Label.new()
			sec.text = "— " + last_section + " —"
			sec.add_theme_font_size_override("font_size", 18)
			vbox.add_child(sec)
		var row := HBoxContainer.new()
		var lab := Label.new()
		lab.text = def[1]
		lab.custom_minimum_size.x = 104
		row.add_child(lab)
		var slider := HSlider.new()
		slider.min_value = float(def[2])
		slider.max_value = float(def[3])
		slider.step = float(def[4])
		slider.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		var key: String = def[0]
		slider.value_changed.connect(func(v: float) -> void:
			params[key] = v
			rebuild()
			if _value_labels.has(key):
				(_value_labels[key] as Label).text = "%.2f" % v)
		row.add_child(slider)
		var val := Label.new()
		val.custom_minimum_size.x = 44
		row.add_child(val)
		vbox.add_child(row)
		_sliders[key] = slider
		_value_labels[key] = val

	# 保存 / 读取自定义预设
	var name_row := HBoxContainer.new()
	_name_edit = LineEdit.new()
	_name_edit.placeholder_text = "预设名"
	_name_edit.text = "my_hero"
	_name_edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	name_row.add_child(_name_edit)
	var save_b := Button.new()
	save_b.text = "保存预设"
	save_b.pressed.connect(func() -> void:
		var path := "user://presets/%s.json" % _name_edit.text.strip_edges()
		_set_status("预设已保存：" + path if save_preset_to(path) else "保存失败"))
	name_row.add_child(save_b)
	var load_b := Button.new()
	load_b.text = "读取预设"
	load_b.pressed.connect(func() -> void:
		var path := "user://presets/%s.json" % _name_edit.text.strip_edges()
		_set_status("预设已读取：" + path if load_preset_from(path) else "没找到该预设"))
	name_row.add_child(load_b)
	vbox.add_child(name_row)

	# 操作按钮
	var act_row := HBoxContainer.new()
	var rand_b := Button.new()
	rand_b.text = "随机捏脸"
	rand_b.pressed.connect(func() -> void:
		randomize_params()
		_set_status("已随机生成"))
	act_row.add_child(rand_b)
	var reset_b := Button.new()
	reset_b.text = "重置"
	reset_b.pressed.connect(func() -> void:
		load_preset_from(BUILTIN_PRESETS["默认"])
		_set_status("已重置"))
	act_row.add_child(reset_b)
	var rot_b := Button.new()
	rot_b.text = "自动旋转"
	rot_b.toggle_mode = true
	rot_b.button_pressed = true
	rot_b.toggled.connect(func(on: bool) -> void: auto_rotate = on)
	act_row.add_child(rot_b)
	vbox.add_child(act_row)

	var export_b := Button.new()
	export_b.text = "导出 GLB 模型"
	export_b.pressed.connect(func() -> void:
		var path := "user://hero_export.glb"
		var err := export_glb(path)
		_set_status("GLB 已导出：" + ProjectSettings.globalize_path(path)
			if err == OK else "导出失败，错误码 %d" % err))
	vbox.add_child(export_b)

	_status = Label.new()
	_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	vbox.add_child(_status)


func _add_option(parent: Container, label_text: String, items: Array,
		on_select: Callable) -> OptionButton:
	var row := HBoxContainer.new()
	var lab := Label.new()
	lab.text = label_text
	lab.custom_minimum_size.x = 104
	row.add_child(lab)
	var opt := OptionButton.new()
	for it in items:
		opt.add_item(it)
	opt.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	opt.item_selected.connect(on_select)
	row.add_child(opt)
	parent.add_child(row)
	return opt


func _sync_ui() -> void:
	for key in _sliders.keys():
		(_sliders[key] as HSlider).set_value_no_signal(_p(key))
		(_value_labels[key] as Label).text = "%.2f" % _p(key)
	if _hair_opt:
		_hair_opt.select(clampi(int(params.get("hair_style", 0)), 0, HAIR_STYLES.size() - 1))
	if _top_opt:
		_top_opt.select(clampi(int(params.get("top_style", 0)), 0, TOP_STYLES.size() - 1))
	if _glasses_check:
		_glasses_check.set_pressed_no_signal(int(params.get("glasses", 0)) == 1)


func _set_status(msg: String) -> void:
	if _status:
		_status.text = msg
	print("[HeroCreator] ", msg)
