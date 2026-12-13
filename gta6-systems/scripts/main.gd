extends Node3D
func _ready() -> void:
	var dual := DualProtagonist.new()
	var social := PhoneSocial.new()
	var gull := WildlifeNPC.new("seagull", Vector3(5, 2, 0))
	var job := RobberyMission.new()
	dual.toggle(); social.on_world_event("robbery")
	gull.tick(Vector3.ZERO, 0.1); job.advance()
	print("sample ok: ", dual.current, " posts=", social.posts.size(), " gull=", gull.state, " phase=", job.phase)
