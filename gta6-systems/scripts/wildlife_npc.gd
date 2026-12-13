class_name WildlifeNPC
extends RefCounted
## 野生动物 NPC：海鸥/码头猫/野猪/海豚，状态机巡逻-受惊逃跑-觅食。
var species := "seagull"
var state := "patrol"
var pos := Vector3.ZERO
var home := Vector3.ZERO
func _init(s: String = "seagull", p: Vector3 = Vector3.ZERO) -> void:
	species = s; pos = p; home = p
func tick(player_pos: Vector3, delta: float) -> String:
	var d := pos.distance_to(player_pos)
	if d < 6.0:
		state = "flee"
		pos += (pos - player_pos).normalized() * delta * 8.0
	elif d > 40.0:
		state = "return"
		pos = pos.move_toward(home, delta * 4.0)
	else:
		state = "forage"
	return state
