class_name DualProtagonist
extends RefCounted
## 原创双主角切换：阿潮（走私船手）/ 阿岚（前海关文员），非 GTA6 人物。
var current := "chao"
var positions := {"chao": Vector3(0,0,0), "lan": Vector3(120,0,40)}
var outfits := {"chao": "dock_jacket", "lan": "office_casual"}
func switch_to(who: String) -> bool:
	if who not in positions: return false
	current = who
	return true
func toggle() -> String:
	current = "lan" if current == "chao" else "chao"
	return current
func partner() -> String:
	return "lan" if current == "chao" else "chao"
