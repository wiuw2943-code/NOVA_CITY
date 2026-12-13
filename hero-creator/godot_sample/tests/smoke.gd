extends SceneTree
## 捏脸系统冒烟测试：载入场景 → 换预设 → 改参数验证几何变化 →
## 预设保存/读取往返 → 导出 GLB 并回读验证。

var failures: Array[String] = []


func check(cond: bool, msg: String) -> void:
	if cond:
		print("PASS: ", msg)
	else:
		failures.append(msg)
		printerr("FAIL: ", msg)


func _init() -> void:
	var scene: PackedScene = load("res://main.tscn")
	check(scene != null, "main.tscn loads")
	var main: Node = scene.instantiate()
	root.add_child(main)
	# _ready 在加入树后同步执行（headless SceneTree 脚本里需等一帧更稳妥）
	await process_frame
	await process_frame

	check(main.part_count() > 40, "hero built with parts=%d" % main.part_count())
	check(main.get_node_or_null("Hero/Head") != null, "head exists")
	check(main.get_node_or_null("Hero/IrisL") != null, "eyes exist")
	check(main.get_node_or_null("Hero/HairCap") != null, "default hair exists")

	# 换硬汉预设：寸头 + 胡须 + 下颌变宽
	var jaw_before: float = (main.get_node("Hero/Jaw") as Node3D).scale.x
	check(main.load_preset_from("res://presets/hard_man.json"), "hard_man preset loads")
	check(main.get_node_or_null("Hero/HairBuzz") != null, "buzz hair applied")
	check(main.get_node_or_null("Hero/Beard") != null, "beard applied")
	var jaw_after: float = (main.get_node("Hero/Jaw") as Node3D).scale.x
	check(jaw_after > jaw_before, "jaw widened %.3f -> %.3f" % [jaw_before, jaw_after])

	# 改单个参数：眼睛放大、长发、眼镜
	var eye_before: float = (main.get_node("Hero/EyeWhiteL") as Node3D).scale.x
	main.apply_params({"eye_size": 1.6, "hair_style": 2, "glasses": 1, "smile": 0.9})
	var eye_after: float = (main.get_node("Hero/EyeWhiteL") as Node3D).scale.x
	check(eye_after > eye_before * 1.4, "eye enlarged %.3f -> %.3f" % [eye_before, eye_after])
	check(main.get_node_or_null("Hero/HairBack") != null, "long hair applied")
	check(main.get_node_or_null("Hero/GlassesBridge") != null, "glasses applied")

	# 预设保存/读取往返
	var save_path := "user://presets/smoke_test.json"
	check(main.save_preset_to(save_path), "preset saved")
	main.apply_params({"eye_size": 0.6, "hair_style": 0})
	check(main.load_preset_from(save_path), "preset reloaded")
	check(absf(float(main.params["eye_size"]) - 1.6) < 0.001, "eye_size roundtrip")
	check(int(main.params["hair_style"]) == 2, "hair_style roundtrip")

	# 随机捏脸不崩
	main.randomize_params()
	check(main.part_count() > 40, "random hero parts=%d" % main.part_count())

	# 回到默认并导出 GLB
	main.load_preset_from("res://presets/default.json")
	var glb_path := "user://hero_smoke_export.glb"
	var err: Error = main.export_glb(glb_path)
	check(err == OK, "export_glb err=%d" % err)
	check(FileAccess.file_exists(glb_path), "glb file exists")
	if FileAccess.file_exists(glb_path):
		var bytes := FileAccess.get_file_as_bytes(glb_path)
		check(bytes.size() > 20000, "glb size=%d" % bytes.size())
		check(bytes.slice(0, 4).get_string_from_ascii() == "glTF", "glb magic glTF")
		# 回读验证
		var doc := GLTFDocument.new()
		var state := GLTFState.new()
		var rerr := doc.append_from_file(glb_path, state)
		check(rerr == OK, "glb re-read err=%d" % rerr)
		if rerr == OK:
			var node := doc.generate_scene(state)
			check(node != null and node.get_child_count() > 40,
				"glb scene children=%d" % (node.get_child_count() if node else -1))
			if node:
				node.free()

	if failures.is_empty():
		print("SMOKE_OK hero_creator all checks passed")
		quit(0)
	else:
		printerr("SMOKE_FAILED count=%d" % failures.size())
		quit(1)
