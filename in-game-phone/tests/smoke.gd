extends SceneTree
## 游戏内手机冒烟测试：呼出/收起、应用打开、控制栏开关与收纳数量。

var fails := 0


func check(cond: bool, msg: String) -> void:
	if cond:
		print("PASS ", msg)
	else:
		fails += 1
		print("FAIL ", msg)


func _init() -> void:
	var scene: PackedScene = load("res://main.tscn")
	check(scene != null, "main scene loads")
	var main = scene.instantiate()
	root.add_child(main)
	await process_frame
	await process_frame

	check(main.phone_open == false, "phone starts hidden")
	check(main.phone.visible == false, "phone node hidden")

	main.toggle_phone()
	check(main.phone_open == true, "toggle opens phone")
	check(main.phone.visible == true, "phone node visible")

	var grid = main.find_child("AppGrid", true, false)
	check(grid != null and grid.get_child_count() == 14, "desktop has 14 apps")

	main.open_app("地图")
	check(main.current_app == "地图", "open map app")
	check(main.app_page.visible and not main.desktop.visible, "app page replaces desktop")
	main.close_app()
	check(main.current_app == "" and main.desktop.visible, "back to desktop")

	check(main.control_open == false, "control bar starts closed")
	main.toggle_control_bar()
	check(main.control_open and main.control_bar.visible, "control bar opens")
	var cgrid = main.find_child("ControlGrid", true, false)
	check(cgrid != null and cgrid.get_child_count() == 6, "control bar keeps 6 mainstream-game functions")

	var before: bool = main.toggles["手电筒"]
	main._on_toggle("手电筒")
	check(main.toggles["手电筒"] == (not before), "toggle flips state")
	check(main.toggles["定位"] == true, "location defaults on")

	main.toggle_control_bar()
	check(not main.control_open, "control bar closes")

	main.toggle_phone()
	check(main.phone_open == false, "toggle hides phone")

	print("SMOKE_OK" if fails == 0 else "SMOKE_FAIL fails=%d" % fails)
	quit(0 if fails == 0 else 1)
