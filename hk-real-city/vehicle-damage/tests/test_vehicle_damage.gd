extends SceneTree
## Headless smoke test: godot --headless --path tests --script test_vehicle_damage.gd
## 模拟撞击扣血，断言状态机切换、模型可见性、冒烟开关、爆炸信号；并实例化三个 GLB。

var _failures := 0


func _check(cond: bool, label: String) -> void:
	if cond:
		print("PASS: ", label)
	else:
		_failures += 1
		printerr("FAIL: ", label)


func _initialize() -> void:
	# --- GLB 可加载 ---
	for state_name in ["intact", "damaged", "wrecked"]:
		var path := "res://vehicle_%s.glb" % state_name
		var scene := load(path) as PackedScene
		_check(scene != null, "load " + path)
		if scene:
			var inst := scene.instantiate()
			root.add_child(inst)
			_check(inst.find_child("wheel_FL", true, false) != null, state_name + " has wheel_FL")
			var has_smoke := inst.find_child("smoke_placeholder_0", true, false) != null
			_check(has_smoke == (state_name != "intact"), state_name + " smoke placeholder presence")
			inst.queue_free()

	# --- 状态机 ---
	var vd_script := load("res://vehicle_damage.gd") as GDScript
	_check(vd_script != null, "load vehicle_damage.gd")
	var vd: Node3D = vd_script.new()
	for n in ["Intact", "Damaged", "Wrecked"]:
		var stub := Node3D.new()
		stub.name = n
		vd.add_child(stub)
	var smoke := GPUParticles3D.new()
	smoke.name = "Smoke"
	vd.add_child(smoke)
	root.add_child(vd)
	if vd.health == 0.0:
		vd._ready()

	var exploded_count := [0]
	vd.exploded.connect(func() -> void: exploded_count[0] += 1)

	_check(vd.state == vd.State.INTACT and vd.health == 100.0, "start intact 100")
	_check(vd.get_node("Intact").visible and not vd.get_node("Damaged").visible, "intact model visible")
	_check(not smoke.emitting, "no smoke when intact")

	vd.take_damage(30.0, Vector3(0, 0, 1))  # 100 -> 70
	_check(vd.state == vd.State.INTACT, "70hp still intact")

	vd.take_damage(25.0, Vector3(1, 0, 0))  # 70 -> 45
	_check(vd.state == vd.State.DAMAGED, "45hp damaged")
	_check(vd.get_node("Damaged").visible and not vd.get_node("Intact").visible, "damaged model visible")
	_check(smoke.emitting, "smoke on when damaged")
	_check(vd.last_hit_direction == Vector3(1, 0, 0), "hit direction recorded")

	vd.take_damage(30.0)  # 45 -> 15
	_check(vd.state == vd.State.WRECKED, "15hp wrecked")
	_check(vd.get_node("Wrecked").visible, "wrecked model visible")
	_check(smoke.emitting and smoke.amount_ratio == 1.0, "heavy smoke when wrecked")

	vd.take_damage(50.0)  # 15 -> 0
	_check(vd.state == vd.State.DESTROYED and vd.health == 0.0, "0hp destroyed")
	_check(exploded_count[0] == 1, "exploded signal once")
	_check(vd.get_node("Wrecked").visible, "wreck remains after explosion")

	vd.take_damage(10.0)
	_check(exploded_count[0] == 1, "no double explosion")

	vd.repair()
	_check(vd.state == vd.State.INTACT and vd.health == 100.0 and not smoke.emitting, "repair restores intact")

	# 边界：恰好 60 -> damaged，恰好 25 -> damaged，24.9 -> wrecked
	vd.take_damage(40.0)
	_check(vd.state == vd.State.DAMAGED, "60hp boundary damaged")
	vd.take_damage(35.0)
	_check(vd.state == vd.State.DAMAGED, "25hp boundary damaged")
	vd.take_damage(0.1)
	_check(vd.state == vd.State.WRECKED, "24.9hp wrecked")

	print("RESULT: ", "ALL PASS" if _failures == 0 else "%d FAILURES" % _failures)
	quit(1 if _failures > 0 else 0)
