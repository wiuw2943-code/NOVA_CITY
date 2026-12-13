extends SceneTree
func _init() -> void:
	var fails := 0
	var check := func(name: String, cond: bool) -> void:
		print(("PASS " if cond else "FAIL ") + name)
		if not cond: fails += 1
	var d := DualProtagonist.new()
	check.call("dual toggle", d.toggle() == "lan" and d.partner() == "chao")
	check.call("dual invalid", not d.switch_to("nobody"))
	var s := PhoneSocial.new()
	var before := s.posts.size()
	s.on_world_event("storm")
	check.call("social event post", s.posts.size() == before + 1)
	check.call("social like", s.like(s.posts[0].id) == 1)
	var w := WildlifeNPC.new("dock_cat", Vector3(3, 0, 0))
	check.call("wildlife flee", w.tick(Vector3.ZERO, 0.1) == "flee")
	check.call("wildlife forage", w.tick(Vector3(20, 0, 0), 0.1) == "forage")
	var r := RobberyMission.new()
	r.advance(); r.advance()
	check.call("robbery execute heat/loot", r.phase == "execute" and r.heat == 3 and r.loot > 0)
	r.advance(); r.change_outfit()
	check.call("robbery escape outfit", r.phase == "escape" and r.heat == 3)
	r.advance(); r.advance()
	check.call("robbery done", r.phase == "done")
	print("FAILURES=", fails)
	quit(1 if fails > 0 else 0)
