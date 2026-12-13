extends Node3D
## HK real city (OSM) detailed + detail layer + LOD, day/night, animated water,
## Nathan Road traffic (MultiMesh), NPC crowd, CC0 showcase + vehicle damage.
## Map data: © OpenStreetMap contributors (ODbL). Models: Kenney/KayKit CC0.
## Coordinates: 1 unit = 1 m, north = -Z, harbour/promenade at z ~= +380..450,
## Nathan Road x ~= -180 (OSM-checked) running north-south. HK drives on the left:
## northbound lanes x=-188/-184 (west), southbound x=-176/-172 (east).

const CITY_DETAILED := "res://assets/hk_tsim_sha_tsui_detailed.glb" # LOD1 base
const CITY_DETAIL := "res://assets/hk_detail_layer.glb" # signs/lamps/trees/furniture
const CITY_LOD2 := "res://assets/hk_tsim_sha_tsui.glb" # far LOD
const KENNEY := "res://assets/kenney/"
const DamageScript := preload("res://assets/vehicle_damage.gd")

const LOD0_MAX_DIST := 1000.0 # detailed + detail layer
const LOD1_MAX_DIST := 1800.0 # detailed only; beyond -> LOD2
const NATHAN_X := -180.0
const TRAFFIC_Z_MIN := -260.0
const TRAFFIC_Z_MAX := 480.0
const TRAFFIC_COUNT := 24

# --- day/night (t: 0=midnight, 0.25=sunrise, 0.5=noon, 0.75=sunset) ---
@export var day_cycle_seconds := 300.0 # full 24h cycle length; <=0 pauses
@export var day_cycle_enabled := true
var time_of_day := 0.42 # default daytime (~10:00)
var daylight_factor := 1.0
var sun_elevation := 1.0

var auto_lod := true
var current_lod := -1
var city_detailed: Node3D
var city_detail: Node3D
var city_lod2: Node3D
var sun: DirectionalLight3D
var env: Environment
var camera: Camera3D
var water_nodes: Array[MeshInstance3D] = []
var water_material: ShaderMaterial
var _emissive_mats: Array = [] # [{mat, base_energy}]

var npcs: Array[Node3D] = []
var npc_walkers: Array[Dictionary] = []
var traffic_cars: Array[Dictionary] = []
var traffic_parts: Array[Dictionary] = [] # MultiMesh per (car type, sub-mesh)
var traffic_time := 0.0
var damage_car: Node3D
var _t := 0.0
var _rng := RandomNumberGenerator.new()

const WATER_SHADER := """
shader_type spatial;
render_mode blend_mix, depth_prepass_alpha, specular_schlick_ggx;
uniform vec4 deep_color : source_color = vec4(0.02, 0.16, 0.28, 0.94);
uniform vec4 shallow_color : source_color = vec4(0.10, 0.42, 0.55, 0.94);
uniform float day_factor = 1.0;
uniform float wave_speed = 1.0;
void fragment() {
	vec3 wp = (INV_VIEW_MATRIX * vec4(VERTEX, 1.0)).xyz;
	float w1 = sin(dot(wp.xz, vec2(0.055, 0.031)) + TIME * 1.15 * wave_speed);
	float w2 = sin(dot(wp.xz, vec2(-0.021, 0.083)) - TIME * 0.8 * wave_speed);
	float w3 = sin(dot(wp.xz, vec2(0.21, -0.17)) + TIME * 2.3 * wave_speed);
	float wave = (w1 + w2) * 0.25 + w3 * 0.08 + 0.5;
	float fresnel = pow(1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0), 3.0);
	vec3 col = mix(deep_color.rgb, shallow_color.rgb, clamp(wave, 0.0, 1.0));
	col *= mix(0.25, 1.0, day_factor);
	ALBEDO = col;
	ALPHA = deep_color.a;
	ROUGHNESS = 0.12;
	SPECULAR = 0.65;
	float glitter = pow(clamp(w1 * w2, 0.0, 1.0), 6.0);
	EMISSION = vec3(0.55, 0.65, 0.8) * glitter * (0.10 + 0.35 * (1.0 - day_factor))
		+ shallow_color.rgb * fresnel * 0.18 * day_factor;
	NORMAL_MAP = vec3(0.5 + w3 * 0.08, 0.5 + w1 * 0.08, 1.0);
	NORMAL_MAP_DEPTH = 0.6;
}
"""

func _ready() -> void:
	_rng.seed = 20261213
	_build_environment()
	_build_city()
	_apply_water_shader()
	_collect_emissive_materials()
	_build_cc0_street()
	_build_traffic()
	_build_npcs()
	_build_damage_car()
	set_lod(camera.position.length())
	set_time_of_day(time_of_day)
	print("HK_SAMPLE_READY lod=", current_lod, " npcs=", npcs.size(),
		" traffic=", traffic_cars.size(), " water_nodes=", water_nodes.size(),
		" emissive_mats=", _emissive_mats.size())

# ---------------------------------------------------------------- environment
func _build_environment() -> void:
	sun = DirectionalLight3D.new()
	sun.name = "Sun"
	sun.shadow_enabled = true
	sun.directional_shadow_max_distance = 1200.0
	add_child(sun)
	var we := WorldEnvironment.new()
	env = Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.fog_enabled = true
	we.environment = env
	add_child(we)
	camera = Camera3D.new()
	camera.name = "Camera"
	camera.position = Vector3(180, 140, 260)
	camera.far = 4500.0
	add_child(camera)
	camera.look_at(Vector3(-60, 20, 0), Vector3.UP)

## Set time of day t in [0,1). Returns daylight factor 0..1. Testable.
func set_time_of_day(t: float) -> float:
	time_of_day = fposmod(t, 1.0)
	sun_elevation = sin((time_of_day - 0.25) * TAU) # -1 midnight, +1 noon
	daylight_factor = smoothstep(-0.08, 0.28, sun_elevation)
	var dusk := clampf(1.0 - absf(sun_elevation) * 3.0, 0.0, 1.0) * daylight_factor
	if sun:
		if sun_elevation > -0.05:
			var elev_deg := clampf(sun_elevation, 0.02, 1.0) * 62.0
			var azimuth := lerpf(-115.0, 115.0, clampf((time_of_day - 0.25) * 2.0, 0.0, 1.0))
			sun.rotation_degrees = Vector3(-elev_deg, azimuth, 0)
			sun.light_energy = lerpf(0.15, 1.25, daylight_factor)
			sun.light_color = Color(1.0, 0.98, 0.92).lerp(Color(1.0, 0.55, 0.3), dusk * 0.8)
		else: # moonlight: dim blue, fixed angle; GLB emissive windows/neon carry the night
			sun.rotation_degrees = Vector3(-38, 40, 0)
			sun.light_energy = 0.12
			sun.light_color = Color(0.55, 0.65, 0.9)
	if env:
		var bg := Color(0.015, 0.03, 0.07).lerp(Color(0.5, 0.72, 0.9), daylight_factor)
		env.background_color = bg.lerp(Color(0.95, 0.55, 0.35), dusk * 0.45)
		env.ambient_light_color = Color(0.12, 0.16, 0.28).lerp(Color(0.7, 0.8, 0.9), daylight_factor)
		env.ambient_light_energy = lerpf(0.35, 0.65, daylight_factor)
		env.fog_light_color = Color(0.03, 0.05, 0.1).lerp(Color(0.75, 0.85, 0.95), daylight_factor)
		env.fog_density = lerpf(0.0007, 0.00035, daylight_factor)
	if water_material:
		water_material.set_shader_parameter("day_factor", daylight_factor)
	# Boost GLB emissive (windows / neon signs / lamp glow) at night.
	var boost := lerpf(2.4, 0.7, daylight_factor)
	for e in _emissive_mats:
		(e["mat"] as BaseMaterial3D).emission_energy_multiplier = float(e["base"]) * boost
	return daylight_factor

# ---------------------------------------------------------------- city + LOD
func _place(path: String, pos: Vector3, rot_y: float, scale_f: float, node_name: String) -> Node3D:
	if not ResourceLoader.exists(path):
		push_warning("missing asset (skipped): " + path)
		return null
	var scene: PackedScene = load(path)
	if scene == null:
		push_error("load failed: " + path)
		return null
	var inst: Node3D = scene.instantiate()
	inst.name = node_name
	inst.position = pos
	inst.rotation.y = rot_y
	inst.scale = Vector3.ONE * scale_f
	add_child(inst)
	return inst

func _build_city() -> void:
	city_detailed = _place(CITY_DETAILED, Vector3.ZERO, 0.0, 1.0, "City_Detailed")
	city_detail = _place(CITY_DETAIL, Vector3.ZERO, 0.0, 1.0, "City_DetailLayer")
	city_lod2 = _place(CITY_LOD2, Vector3.ZERO, 0.0, 1.0, "City_LOD2")
	if city_detailed == null and city_lod2 != null:
		push_warning("detailed GLB missing; LOD2 used for all distances")

## Distance LOD switch. Returns level 0/1/2. Testable.
## <1000: detailed+detail, 1000..1800: detailed only, >1800: LOD2 only.
func set_lod(distance: float) -> int:
	var level := 0
	if distance > LOD1_MAX_DIST:
		level = 2
	elif distance >= LOD0_MAX_DIST:
		level = 1
	if city_detailed == null:
		level = 2 # fallback: only LOD2 available
	current_lod = level
	if city_detailed:
		city_detailed.visible = level <= 1
	if city_detail:
		city_detail.visible = level == 0
	if city_lod2:
		city_lod2.visible = level == 2 or city_detailed == null
	return level

func _collect_mesh_instances(node: Node, out: Array) -> void:
	if node is MeshInstance3D:
		out.append(node)
	for c in node.get_children():
		_collect_mesh_instances(c, out)

func _apply_water_shader() -> void:
	water_nodes.clear()
	var shader := Shader.new()
	shader.code = WATER_SHADER
	water_material = ShaderMaterial.new()
	water_material.shader = shader
	for city in [city_detailed, city_lod2]:
		if city == null:
			continue
		var meshes: Array = []
		_collect_mesh_instances(city, meshes)
		for mi in meshes:
			if (mi as Node).name.to_lower().contains("water"):
				(mi as MeshInstance3D).material_override = water_material
				water_nodes.append(mi)
	if water_nodes.is_empty():
		push_warning("no Water node found; water shader not applied (scene continues)")

func _collect_emissive_materials() -> void:
	_emissive_mats.clear()
	var seen := {}
	for city in [city_detailed, city_detail]:
		if city == null:
			continue
		var meshes: Array = []
		_collect_mesh_instances(city, meshes)
		for mi in meshes:
			var mesh: Mesh = (mi as MeshInstance3D).mesh
			if mesh == null:
				continue
			for s in mesh.get_surface_count():
				var mat := mesh.surface_get_material(s)
				if mat is BaseMaterial3D and (mat as BaseMaterial3D).emission_enabled \
						and not seen.has(mat.get_instance_id()):
					seen[mat.get_instance_id()] = true
					_emissive_mats.append({"mat": mat,
						"base": maxf((mat as BaseMaterial3D).emission_energy_multiplier, 0.01)})

# ---------------------------------------------------------------- CC0 street
func _build_cc0_street() -> void:
	# CC0 showcase row on a flat apron south of the OSM block (z = +330). Kept as-is.
	var apron := MeshInstance3D.new()
	apron.name = "CC0Apron"
	var box := BoxMesh.new()
	box.size = Vector3(220, 1, 60)
	apron.mesh = box
	apron.position = Vector3(0, -0.5, 330)
	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.35, 0.37, 0.4)
	apron.material_override = mat
	add_child(apron)
	var buildings := [
		"city-kit-commercial/building-a.glb",
		"city-kit-commercial/building-skyscraper-a.glb",
		"city-kit-commercial/building-e.glb",
		"city-kit-suburban/building-type-a.glb",
		"city-kit-suburban/building-type-f.glb",
	]
	for i in buildings.size():
		_place(KENNEY + buildings[i], Vector3(-80 + i * 40, 0, 345), 0.0, 6.0, "CC0Building%d" % i)
	var cars := ["sedan", "taxi", "police", "suv", "van", "truck", "ambulance"]
	for i in cars.size():
		_place(KENNEY + "car-kit/" + cars[i] + ".glb",
			Vector3(-72 + i * 24, 0, 322), PI / 2.0, 2.2, "CC0Car_" + cars[i])
	var props := [
		"city-kit-roads/light-curved.glb", "city-kit-roads/traffic-light.glb",
		"city-kit-roads/road-sign-stop.glb", "city-kit-roads/construction-cone.glb",
		"city-kit-roads/dumpster.glb", "city-kit-suburban/tree-large.glb",
		"city-kit-suburban/tree-small.glb", "city-kit-suburban/planter.glb",
	]
	for i in props.size():
		_place(KENNEY + props[i], Vector3(-84 + i * 24, 0, 312), 0.0, 2.0, "CC0Prop%d" % i)

# ---------------------------------------------------------------- traffic
## Nathan Road traffic via MultiMesh: one draw call per (car type, sub-mesh),
## so 24 cars cost ~16 draw calls instead of ~130 instanced surfaces.
func _build_traffic() -> void:
	var types := ["sedan", "taxi", "police"]
	# Left-hand traffic: northbound (-Z) on west lanes, southbound (+Z) on east.
	var lanes := [
		{"x": -188.0, "dir": -1.0}, {"x": -184.0, "dir": -1.0},
		{"x": -176.0, "dir": 1.0}, {"x": -172.0, "dir": 1.0},
	]
	var per_type := {}
	for i in TRAFFIC_COUNT:
		var type_name: String = types[i % types.size()]
		var lane: Dictionary = lanes[i % lanes.size()]
		var slot := int(per_type.get(type_name, 0))
		per_type[type_name] = slot + 1
		var span := TRAFFIC_Z_MAX - TRAFFIC_Z_MIN
		traffic_cars.append({
			"type": type_name, "slot": slot,
			"lane_x": float(lane["x"]), "dir": float(lane["dir"]),
			"z": clampf(TRAFFIC_Z_MIN + span * float(i) / float(TRAFFIC_COUNT)
				+ _rng.randf_range(-12.0, 12.0), TRAFFIC_Z_MIN, TRAFFIC_Z_MAX),
			"cruise": _rng.randf_range(8.0, 13.0), "speed": 10.0,
		})
	var traffic_root := Node3D.new()
	traffic_root.name = "Traffic"
	add_child(traffic_root)
	for type_name in types:
		var path: String = KENNEY + "car-kit/" + type_name + ".glb"
		if not ResourceLoader.exists(path):
			push_warning("traffic car missing: " + path)
			continue
		var template: Node3D = (load(path) as PackedScene).instantiate()
		var parts: Array = [] # [{mesh, local Transform3D}]
		_collect_parts(template, Transform3D.IDENTITY, parts)
		template.free()
		for p in parts:
			var mm := MultiMesh.new()
			mm.transform_format = MultiMesh.TRANSFORM_3D
			mm.mesh = p["mesh"]
			mm.instance_count = int(per_type.get(type_name, 0))
			var mmi := MultiMeshInstance3D.new()
			mmi.name = "TrafficMM_%s_%d" % [type_name, traffic_parts.size()]
			mmi.multimesh = mm
			mmi.custom_aabb = AABB(Vector3(-260, -5, -320), Vector3(160, 40, 860))
			traffic_root.add_child(mmi)
			traffic_parts.append({"mm": mm, "type": type_name, "local": p["local"]})
	update_traffic(0.0)

func _collect_parts(node: Node, parent_xform: Transform3D, out: Array) -> void:
	var xform := parent_xform
	if node is Node3D:
		xform = parent_xform * (node as Node3D).transform
	if node is MeshInstance3D and (node as MeshInstance3D).mesh:
		out.append({"mesh": (node as MeshInstance3D).mesh, "local": xform})
	for c in node.get_children():
		_collect_parts(c, xform, out)

func traffic_light_green() -> bool:
	return fposmod(traffic_time, 14.0) < 9.0 # N-S green 9s, red 5s

## Advance traffic; wraps at both ends, slows for red lights at cross streets.
func update_traffic(delta: float) -> void:
	traffic_time += delta
	var intersections := [-140.0, 40.0, 220.0, 400.0]
	for car in traffic_cars:
		var dir := float(car["dir"])
		var target := float(car["cruise"])
		if not traffic_light_green():
			for iz in intersections:
				var ahead: float = (float(iz) - float(car["z"])) * dir # >0: stop line ahead
				if ahead > 4.0 and ahead < 34.0:
					target = minf(target, float(car["cruise"]) * clampf((ahead - 5.0) / 29.0, 0.0, 1.0))
		car["speed"] = lerpf(float(car["speed"]), target, clampf(delta * 1.6, 0.0, 1.0))
		var z := float(car["z"]) + dir * float(car["speed"]) * delta
		if z > TRAFFIC_Z_MAX:
			z = TRAFFIC_Z_MIN + (z - TRAFFIC_Z_MAX)
		elif z < TRAFFIC_Z_MIN:
			z = TRAFFIC_Z_MAX - (TRAFFIC_Z_MIN - z)
		car["z"] = z
	# Write MultiMesh instance transforms (car model front = +Z).
	for part in traffic_parts:
		var mm: MultiMesh = part["mm"]
		for car in traffic_cars:
			if car["type"] != part["type"]:
				continue
			var rot_y := 0.0 if float(car["dir"]) > 0.0 else PI
			var basis := Basis.from_euler(Vector3(0, rot_y, 0)).scaled(Vector3.ONE * 1.5)
			var car_xform := Transform3D(basis,
				Vector3(float(car["lane_x"]), 0.15, float(car["z"])))
			mm.set_instance_transform(int(car["slot"]), car_xform * (part["local"] as Transform3D))

# ---------------------------------------------------------------- NPCs
func _find_anim_player(node: Node) -> AnimationPlayer:
	if node is AnimationPlayer:
		return node
	for c in node.get_children():
		var found := _find_anim_player(c)
		if found:
			return found
	return null

func _play_first_matching(ap: AnimationPlayer, keys: Array) -> String:
	if ap == null:
		return ""
	for anim_name in ap.get_animation_list():
		var lower := anim_name.to_lower()
		for k in keys:
			if lower.contains(k):
				ap.play(anim_name)
				return anim_name
	return ""

func _build_npcs() -> void:
	# 16 NPCs: 10 patrolling the harbour promenade (z~400-414), 5 on the CC0
	# showcase street (z=318), plus the Knight. Mostly walk, a few idle.
	var models := ["character-female-a", "character-male-c", "character-worker"]
	var spots: Array = [] # [x, z, range, walking]
	for i in 10:
		spots.append([-180.0 + i * 40.0, 400.0 + float(i % 3) * 7.0,
			26.0 + float(i % 4) * 8.0, i % 5 != 4])
	for i in 5:
		spots.append([-60.0 + i * 30.0, 318.0, 14.0, i % 3 != 2])
	for i in spots.size():
		var s: Array = spots[i]
		var model: String = models[i % models.size()]
		var inst := _place(KENNEY + "mini-characters/" + model + ".glb",
			Vector3(float(s[0]), 0, float(s[1])), PI / 2.0, 2.0,
			"NPC_%02d_%s" % [i, model])
		if inst == null:
			continue
		npcs.append(inst)
		var ap := _find_anim_player(inst)
		_play_first_matching(ap, ["walk"] if s[3] else ["idle"])
		if s[3]:
			npc_walkers.append({"node": inst, "x0": float(s[0]),
				"range": float(s[2]), "speed": _rng.randf_range(0.10, 0.22),
				"phase": _rng.randf() * TAU})
	var knight := _place("res://assets/Knight.glb", Vector3(70, 0, 318), -PI / 2.0, 2.0, "NPC_Knight")
	if knight:
		npcs.append(knight)
		_play_first_matching(_find_anim_player(knight), ["walking", "walk"])
		npc_walkers.append({"node": knight, "x0": 70.0, "range": 18.0,
			"speed": 0.16, "phase": 1.0})

func update_npcs() -> void:
	for w in npc_walkers:
		var n: Node3D = w["node"]
		var ph := _t * float(w["speed"]) + float(w["phase"])
		n.position.x = float(w["x0"]) + sin(ph) * float(w["range"])
		n.rotation.y = PI / 2.0 if cos(ph) >= 0.0 else -PI / 2.0

# ---------------------------------------------------------------- damage demo
func _build_damage_car() -> void:
	damage_car = Node3D.new()
	damage_car.name = "DamageCar"
	damage_car.position = Vector3(-95, 0, 322)
	damage_car.rotation.y = PI / 2.0
	damage_car.scale = Vector3.ONE * 1.6
	damage_car.set_script(DamageScript)
	add_child(damage_car)
	for state_name in ["intact", "damaged", "wrecked"]:
		var scene: PackedScene = load("res://assets/vehicle_%s.glb" % state_name)
		var inst: Node3D = scene.instantiate()
		inst.name = state_name.capitalize()
		damage_car.add_child(inst)
	if damage_car.has_method("_ready"):
		damage_car.call("_ready")
	print("DamageCar health=", damage_car.get("health") if "health" in damage_car else "?")

func _process(delta: float) -> void:
	_t += delta
	if day_cycle_enabled and day_cycle_seconds > 0.0:
		set_time_of_day(time_of_day + delta / day_cycle_seconds)
	if auto_lod and camera:
		var d := camera.global_position.length()
		var want := 2 if d > LOD1_MAX_DIST else (1 if d >= LOD0_MAX_DIST else 0)
		if city_detailed == null:
			want = 2
		if want != current_lod:
			set_lod(d)
	update_npcs()
	update_traffic(delta)
	# Damage demo cycle: first crash after 10s, then every 6s, repair at 0.
	if damage_car and _t > 10.0 and int(_t) % 6 == 0 and Engine.get_process_frames() % 60 == 0:
		if damage_car.has_method("take_damage"):
			damage_car.call("take_damage", 30.0, Vector3.FORWARD)
			if float(damage_car.get("health")) <= 0.0 and damage_car.has_method("repair"):
				damage_car.call("repair")
