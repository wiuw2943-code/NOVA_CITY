class_name RobberyMission
extends RefCounted
## 抢劫任务框架：踩点-准备-动手-撤离-销赃，双主角分工，通缉热度。
var phase := "scout"
var loot := 0
var heat := 0  # 0-6 星
var roles := {"chao": "driver", "lan": "inside"}
const PHASES := ["scout", "prepare", "execute", "escape", "fence", "done"]
func advance() -> String:
	var i := PHASES.find(phase)
	if i >= 0 and i < PHASES.size() - 1:
		phase = PHASES[i + 1]
		if phase == "execute": heat = mini(heat + 3, 6); loot = 50000
		if phase == "escape": heat = mini(heat + 1, 6)
		if phase == "fence": heat = maxi(heat - 2, 0)
	return phase
func change_outfit() -> void: heat = maxi(heat - 1, 0)  # 换装降热度
func fail() -> void: phase = "failed"; loot = 0
