extends SceneTree
## Headless verification: detailed city + detail layer + LOD switching,
## day/night, water shader, Nathan Road traffic, NPC crowd, CC0 street,
## vehicle damage. Prints PERF_JSON {...} and SMOKE_OK / SMOKE_FAIL.
## Budgets (phone): visible tris < 350k, draw-call estimate < 220 at LOD0.

var failures: Array[String] = []

func _check(cond: bool, label: String) -> void:
	if cond:
		print("PASS ", label)
	else:
		failures.append(label)
		print("FAIL ", label)

func _mesh_tris(mesh: Mesh) -> int:
	var total := 0
	for s in mesh.get_surface_count():
		var arrays := mesh.surface_get_arrays(s)
		if arrays.size() > Mesh.ARRAY_INDEX and arrays[Mesh.ARRAY_INDEX] != null:
			total += (arrays[Mesh.ARRAY_INDEX] as PackedInt32Array).size() / 3
		elif arrays.size() > Mesh.ARRAY_VERTEX and arrays[Mesh.ARRAY_VERTEX] != null:
			total += (arrays[Mesh.ARRAY_VERTEX] as PackedVector3Array).size() / 3
	return total

## Visible-only tris: hidden LODs / damage states excluded; MultiMesh
## instances multiply their mesh tris.
func _visible_tris(node: Node) -> int:
	if node is Node3D and not (node as Node3D).visible:
		return 0
	var total := 0
	if node is MeshInstance3D and (node as MeshInstance3D).mesh:
		total += _mesh_tris((node as MeshInstance3D).mesh)
	elif node is MultiMeshInstance3D:
		var mm := (node as MultiMeshInstance3D).multimesh
		if mm and mm.mesh:
			total += _mesh_tris(mm.mesh) * mm.instance_count
	for c in node.get_children():
		total += _visible_tris(c)
	return total

## Draw-call estimate: one per visible mesh surface, one per MultiMesh.
## (Shadow pass not counted; real GPU numbers need device test.)
func _visible_draw_calls(node: Node) -> int:
	if node is Node3D and not (node as Node3D).visible:
		return 0
	var total := 0
	if node is MeshInstance3D and (node as MeshInstance3D).mesh:
		total += (node as MeshInstance3D).mesh.get_surface_count()
	elif node is MultiMeshInstance3D:
		total += 1
	for c in node.get_children():
		total += _visible_draw_calls(c)
	return total

func _find_anim_players(node: Node, out: Array) -> void:
	if node is AnimationPlayer:
		out.append(node)
	for c in node.get_children():
		_find_anim_players(c, out)

func _init() -> void:
	var t0 := Time.get_ticks_msec()
	var scene: PackedScene = load("res://main.tscn")
	_check(scene != null, "main scene loads")
	var root_node: Node = scene.instantiate()
	get_root().add_child(root_node)
	await process_frame
	await process_frame
	var load_ms := Time.get_ticks_msec() - t0
	root_node.set("auto_lod", false)
	root_node.set("day_cycle_enabled", false)

	# --- city layers ---
	var detailed := root_node.get_node_or_null("City_Detailed") as Node3D
	var detail := root_node.get_node_or_null("City_DetailLayer") as Node3D
	var lod2 := root_node.get_node_or_null("City_LOD2") as Node3D
	_check(detailed != null, "detailed city present")
	_check(detail != null, "detail layer present")
	_check(lod2 != null, "LOD2 city present")
	var detailed_tris := _visible_tris(detailed) if detailed else 0
	var detail_tris := _visible_tris(detail) if detail else 0
	_check(detailed_tris > 50000, "detailed tris > 50000 (got %d)" % detailed_tris)
	_check(detail_tris > 100000, "detail tris > 100000 (got %d)" % detail_tris)

	# --- LOD switching ---
	_check(int(root_node.call("set_lod", 500.0)) == 0, "set_lod(500) == 0")
	_check(detailed.visible and detail.visible and not lod2.visible,
		"LOD0: detailed+detail visible, LOD2 hidden")
	var tris_lod0 := _visible_tris(root_node)
	var draws_lod0 := _visible_draw_calls(root_node)
	_check(int(root_node.call("set_lod", 999.0)) == 0, "set_lod(999) == 0")
	_check(int(root_node.call("set_lod", 1000.0)) == 1, "set_lod(1000) == 1")
	_check(detailed.visible and not detail.visible and not lod2.visible,
		"LOD1: detailed only")
	var tris_lod1 := _visible_tris(root_node)
	var draws_lod1 := _visible_draw_calls(root_node)
	_check(int(root_node.call("set_lod", 1800.0)) == 1, "set_lod(1800) == 1")
	_check(int(root_node.call("set_lod", 1801.0)) == 2, "set_lod(1801) == 2")
	_check(not detailed.visible and not detail.visible and lod2.visible,
		"LOD2: LOD2 only")
	var tris_lod2 := _visible_tris(root_node)
	var draws_lod2 := _visible_draw_calls(root_node)
	_check(tris_lod0 > tris_lod1 and tris_lod1 > tris_lod2,
		"tris decrease per LOD (%d > %d > %d)" % [tris_lod0, tris_lod1, tris_lod2])
	root_node.call("set_lod", 500.0)
	_check(tris_lod0 < 350000, "LOD0 visible tris < 350k budget (got %d)" % tris_lod0)
	_check(draws_lod0 < 220, "LOD0 draw-call est < 220 budget (got %d)" % draws_lod0)

	# --- water shader ---
	var water_nodes: Array = root_node.get("water_nodes")
	_check(water_nodes.size() >= 1, "water nodes found (got %d)" % water_nodes.size())
	var water_ok := false
	for wn in water_nodes:
		var m := (wn as MeshInstance3D).material_override
		if m is ShaderMaterial and (m as ShaderMaterial).shader \
				and (m as ShaderMaterial).shader.code.contains("TIME"):
			water_ok = true
	_check(water_ok, "water ShaderMaterial with TIME waves applied")

	# --- day / night ---
	var day_factor := float(root_node.call("set_time_of_day", 0.5))
	var sun := root_node.get_node_or_null("Sun") as DirectionalLight3D
	_check(day_factor > 0.9, "noon daylight > 0.9 (got %.2f)" % day_factor)
	_check(sun != null and sun.light_energy > 1.0,
		"noon sun energy > 1 (got %.2f)" % (sun.light_energy if sun else -1.0))
	var noon_bg: Color = (root_node.get("env") as Environment).background_color
	var night_factor := float(root_node.call("set_time_of_day", 0.0))
	_check(night_factor < 0.1, "midnight daylight < 0.1 (got %.2f)" % night_factor)
	_check(sun.light_energy < 0.3, "midnight moon energy < 0.3 (got %.2f)" % sun.light_energy)
	var night_bg: Color = (root_node.get("env") as Environment).background_color
	_check(night_bg.get_luminance() < noon_bg.get_luminance() * 0.3,
		"night bg much darker than noon")
	_check(float(root_node.call("set_time_of_day", 1.5)) == float(root_node.call("set_time_of_day", 0.5)),
		"set_time_of_day wraps")
	var default_factor := float(root_node.call("set_time_of_day", 0.42))
	_check(default_factor > 0.7, "default time is daytime (factor %.2f)" % default_factor)
	_check(float(root_node.get("day_cycle_seconds")) > 0.0, "day cycle period adjustable > 0")

	# --- CC0 showcase street (kept) ---
	var cars := 0
	var buildings := 0
	var props := 0
	for c in root_node.get_children():
		if c.name.begins_with("CC0Car_"):
			cars += 1
		elif c.name.begins_with("CC0Building"):
			buildings += 1
		elif c.name.begins_with("CC0Prop"):
			props += 1
	_check(cars == 7, "CC0 cars == 7 (got %d)" % cars)
	_check(buildings == 5, "CC0 buildings == 5 (got %d)" % buildings)
	_check(props == 8, "CC0 props == 8 (got %d)" % props)

	# --- traffic ---
	var traffic: Array = root_node.get("traffic_cars")
	_check(traffic.size() >= 20, "traffic cars >= 20 (got %d)" % traffic.size())
	var parts: Array = root_node.get("traffic_parts")
	_check(parts.size() > 0 and parts.size() <= 24,
		"traffic MultiMesh parts <= 24 draw calls (got %d)" % parts.size())
	var north := 0
	var south := 0
	var lane_counts := {}
	for car in traffic:
		var lx := float(car["lane_x"])
		lane_counts[lx] = int(lane_counts.get(lx, 0)) + 1
		_check(float(car["z"]) >= -260.0 and float(car["z"]) <= 480.0,
			"traffic z in cycle range -260..480 (got %.1f)" % float(car["z"]))
		if float(car["dir"]) < 0.0:
			north += 1
			_check(lx == -188.0 or lx == -184.0,
				"northbound lane x in {-188,-184} west/left (got %.0f)" % lx)
		else:
			south += 1
			_check(lx == -176.0 or lx == -172.0,
				"southbound lane x in {-176,-172} east/left (got %.0f)" % lx)
	_check(north >= 8 and south >= 8, "traffic both directions (%d N / %d S)" % [north, south])
	_check(lane_counts.size() == 4, "traffic uses exactly 4 Nathan lanes (got %d)" % lane_counts.size())
	root_node.set("traffic_time", 0.0) # green phase
	var z_before := float(traffic[0]["z"])
	root_node.call("update_traffic", 1.0)
	_check(absf(float(traffic[0]["z"]) - z_before) > 1.0,
		"traffic moves (%.1f -> %.1f)" % [z_before, float(traffic[0]["z"])])
	# Wrap-around: push a southbound car past the south end (z=480 -> near -260).
	for car in traffic:
		if float(car["dir"]) > 0.0:
			car["z"] = 479.0
			car["speed"] = 12.0
			root_node.call("update_traffic", 1.0)
			_check(float(car["z"]) >= -260.0 and float(car["z"]) < -240.0,
				"southbound wraps 480 -> -260 end (z=%.1f)" % float(car["z"]))
			break
	# Wrap-around: push a northbound car past the north end (z=-260 -> near 480).
	for car in traffic:
		if float(car["dir"]) < 0.0:
			car["z"] = -259.0
			car["speed"] = 12.0
			root_node.call("update_traffic", 1.0)
			_check(float(car["z"]) <= 480.0 and float(car["z"]) > 460.0,
				"northbound wraps -260 -> 480 end (z=%.1f)" % float(car["z"]))
			break

	# --- NPC crowd ---
	var npcs: Array = []
	for c in root_node.get_children():
		if c.name.begins_with("NPC_"):
			npcs.append(c)
	_check(npcs.size() >= 16, "NPCs >= 16 (got %d)" % npcs.size())
	var anim_report := {}
	var playing := 0
	for npc in npcs:
		var aps: Array = []
		_find_anim_players(npc, aps)
		_check(aps.size() >= 1, "%s has AnimationPlayer" % npc.name)
		if aps.size() >= 1:
			var ap: AnimationPlayer = aps[0]
			anim_report[npc.name] = {"count": ap.get_animation_list().size(),
				"playing": ap.current_animation}
			_check(ap.get_animation_list().size() >= 10,
				"%s animations >= 10 (got %d)" % [npc.name, ap.get_animation_list().size()])
			if ap.is_playing():
				playing += 1
	_check(playing == npcs.size(), "all NPC animations playing (%d/%d)" % [playing, npcs.size()])
	var walkers: Array = root_node.get("npc_walkers")
	_check(walkers.size() >= 10, "patrolling NPCs >= 10 (got %d)" % walkers.size())
	var npc0 := (walkers[0]["node"] as Node3D)
	var x_before := npc0.position.x
	root_node.set("_t", float(root_node.get("_t")) + 3.0)
	root_node.call("update_npcs")
	_check(absf(npc0.position.x - x_before) > 0.1,
		"NPC patrol moves (%.1f -> %.1f)" % [x_before, npc0.position.x])

	# --- vehicle damage demo (kept) ---
	var dc := root_node.get_node_or_null("DamageCar")
	_check(dc != null, "DamageCar present")
	if dc:
		_check(float(dc.get("health")) == 100.0, "damage health starts 100")
		dc.call("take_damage", 55.0, Vector3.FORWARD)
		_check(int(dc.get("state")) == 1, "health 45 -> DAMAGED")
		_check((dc.get_node("Damaged") as Node3D).visible, "damaged model visible")
		dc.call("take_damage", 35.0, Vector3.FORWARD)
		_check(int(dc.get("state")) == 2, "health 10 -> WRECKED")
		dc.call("take_damage", 20.0, Vector3.FORWARD)
		_check(int(dc.get("state")) == 3, "health 0 -> DESTROYED")
		dc.call("repair")
		_check(int(dc.get("state")) == 0, "repair -> INTACT")

	var perf := {
		"detailed_tris": detailed_tris,
		"detail_layer_tris": detail_tris,
		"visible_tris_lod0": tris_lod0,
		"visible_tris_lod1": tris_lod1,
		"visible_tris_lod2": tris_lod2,
		"draw_call_est_lod0": draws_lod0,
		"draw_call_est_lod1": draws_lod1,
		"draw_call_est_lod2": draws_lod2,
		"traffic_cars": traffic.size(),
		"traffic_multimesh_draw_calls": parts.size(),
		"npc_count": npcs.size(),
		"scene_load_ms_headless": load_ms,
		"budget": {"tris_max": 350000, "draw_calls_max": 220,
			"lod0_within_budget": tris_lod0 < 350000 and draws_lod0 < 220},
		"npc_animations": anim_report,
		"note": "visible tris/draw calls counted per LOD (MultiMesh instances expanded for tris, 1 draw call each); shadow pass excluded; real GPU numbers need device test",
	}
	print("PERF_JSON ", JSON.stringify(perf))
	var f := FileAccess.open("res://perf_report.json", FileAccess.WRITE)
	if f:
		f.store_string(JSON.stringify(perf, "\t"))
	if failures.is_empty():
		print("SMOKE_OK")
		quit(0)
	else:
		print("SMOKE_FAIL ", failures)
		quit(1)
