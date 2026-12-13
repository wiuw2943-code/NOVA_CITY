extends Control
## 游戏内手机：NOVA OS 装进游戏手机
## 呼出/收起（P 键或右下角按钮），桌面应用，呼出控制栏收纳次要功能，液态玻璃。

const PHONE_W := 308.0
const PHONE_H := 584.0

var phone_open := false
var control_open := false
var current_app := ""
var toggles: Dictionary = {}

var phone: Control
var desktop: VBoxContainer
var app_page: VBoxContainer
var app_title: Label
var app_body: Label
var control_bar: PanelContainer
var clock_label: Label
var status_time: Label
var hint_label: Label
var toggle_buttons: Dictionary = {}

const APPS := [
	["时钟", "时", Color(0.15, 0.15, 0.2), "世界时钟\n香港  --:--\n东京  +1 小时\n伦敦  -8 小时\n\n闹钟 07:00 上学"],
	["天气", "天", Color(0.2, 0.55, 0.95), "维港  24°C 晴\n湿度 68%  风速 3 级\n\n明日 23~27°C 多云\n后日 22~26°C 有雨"],
	["备忘", "备", Color(0.95, 0.8, 0.25), "· 维港码头接货\n· 修车厂取车\n· 别忘了带身份证\n· 晚上去庙街"],
	["任务", "任", Color(0.9, 0.35, 0.3), "主线：维港风云\n□ 去尖沙咀码头\n□ 甩掉跟踪的车\n□ 回安全屋\n\n支线：帮阿婆找猫"],
	["地图", "图", Color(0.25, 0.75, 0.45), "尖沙咀 ── 弥敦道\n  海港城    星光大道\n      维多利亚港\n  中环 ── 铜锣湾\n\n当前位置：尖东"],
	["相机", "相", Color(0.45, 0.45, 0.55), "拍照模式\n夜景 / 人像 / 全景\n\n相册 128 张"],
	["音乐", "乐", Color(0.9, 0.3, 0.55), "正在播放\n《海阔天空》\n\n播放列表：粤语金曲"],
	["信息", "信", Color(0.3, 0.85, 0.4), "阿强：码头见\n妈妈：早点回家\n银行：余额变动提醒"],
	["通讯录", "讯", Color(0.55, 0.5, 0.9), "阿强\n妈妈\n修车厂老李\n茶餐厅阿姐"],
	["银行", "银", Color(0.85, 0.65, 0.2), "余额 HK$ 12,480\n本月支出 HK$ 2,310\n\n转账 / 缴费 / 记录"],
	["商店", "店", Color(0.2, 0.7, 0.85), "应用商店\n推荐：地图离线包\n推荐：粤语输入法"],
	["浏览器", "览", Color(0.35, 0.6, 1.0), "主页\n新闻 · 天气 · 论坛\n\n书签 6 个"],
	["文件", "文", Color(0.95, 0.6, 0.25), "下载 / 文档 / 图片\n录音 / 截图\n\n存储 38.2 / 128 GB"],
	["设置", "设", Color(0.6, 0.6, 0.65), "显示与亮度\n声音与振动\n通知\n关于本机 NOVA OS"],
]

const DOCK := ["信息", "地图", "音乐", "相机"]

# 控制栏只留主流游戏里需要的（液态玻璃样式保留）
const CONTROL_ITEMS := [
	"手电筒", "定位", "勿扰模式",
	"截图", "省电模式", "深色模式",
]


func _ready() -> void:
	_build_background_ui()
	_build_phone()
	_update_clock()
	var timer := Timer.new()
	timer.wait_time = 1.0
	timer.autostart = true
	timer.timeout.connect(_update_clock)
	add_child(timer)
	if "--capture" in OS.get_cmdline_user_args():
		_capture_preview()


func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and not event.echo:
		if event.keycode == KEY_P or event.keycode == KEY_TAB:
			toggle_phone()
		elif event.keycode == KEY_ESCAPE and phone_open:
			if current_app != "":
				close_app()
			elif control_open:
				toggle_control_bar()
			else:
				toggle_phone()


# ---------- 背景（假游戏画面） ----------

func _draw() -> void:
	var r := get_rect()
	# 黄昏天空渐变
	for i in 24:
		var t := float(i) / 24.0
		var c := Color(0.12, 0.2, 0.45).lerp(Color(0.95, 0.55, 0.35), t)
		draw_rect(Rect2(0, r.size.y * 0.62 * t, r.size.x, r.size.y * 0.62 / 24.0 + 1), c)
	# 远山
	draw_colored_polygon(PackedVector2Array([
		Vector2(0, r.size.y * 0.62), Vector2(r.size.x * 0.25, r.size.y * 0.4),
		Vector2(r.size.x * 0.5, r.size.y * 0.62)]), Color(0.16, 0.22, 0.38, 0.8))
	draw_colored_polygon(PackedVector2Array([
		Vector2(r.size.x * 0.4, r.size.y * 0.62), Vector2(r.size.x * 0.7, r.size.y * 0.36),
		Vector2(r.size.x, r.size.y * 0.62)]), Color(0.13, 0.18, 0.33, 0.85))
	# 楼群剪影 + 窗光
	var rng := RandomNumberGenerator.new()
	rng.seed = 42
	var x := 0.0
	while x < r.size.x:
		var bw := rng.randf_range(46.0, 96.0)
		var bh := rng.randf_range(r.size.y * 0.18, r.size.y * 0.44)
		var top := r.size.y * 0.72 - bh
		draw_rect(Rect2(x, top, bw, bh), Color(0.08, 0.1, 0.18))
		for wy in range(int(top) + 10, int(r.size.y * 0.72) - 8, 16):
			for wx in range(int(x) + 7, int(x + bw) - 7, 14):
				if rng.randf() < 0.45:
					draw_rect(Rect2(wx, wy, 6, 8), Color(1.0, 0.85, 0.45, 0.9))
		x += bw + rng.randf_range(2.0, 10.0)
	# 海面
	draw_rect(Rect2(0, r.size.y * 0.72, r.size.x, r.size.y * 0.28), Color(0.07, 0.16, 0.3))
	for i in 60:
		var lx := rng.randf_range(0, r.size.x)
		var ly := rng.randf_range(r.size.y * 0.74, r.size.y * 0.97)
		draw_line(Vector2(lx, ly), Vector2(lx + rng.randf_range(14, 46), ly),
			Color(1.0, 0.75, 0.45, rng.randf_range(0.15, 0.5)), 2.0)


func _build_background_ui() -> void:
	hint_label = _label("维港风云 · 按 P 呼出手机", 20, Color(1, 1, 1, 0.92))
	hint_label.position = Vector2(24, 20)
	add_child(hint_label)
	var sub := _label("手机里是完整的 NOVA OS，控制栏收纳次要功能", 14, Color(1, 1, 1, 0.65))
	sub.position = Vector2(24, 50)
	add_child(sub)

	var btn := Button.new()
	btn.text = "手机"
	btn.custom_minimum_size = Vector2(76, 76)
	btn.add_theme_font_size_override("font_size", 20)
	btn.add_theme_stylebox_override("normal", _glass(Color(1, 1, 1, 0.22), 38))
	btn.add_theme_stylebox_override("hover", _glass(Color(1, 1, 1, 0.34), 38))
	btn.add_theme_stylebox_override("pressed", _glass(Color(1, 1, 1, 0.45), 38))
	btn.add_theme_color_override("font_color", Color.WHITE)
	btn.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)
	btn.position = Vector2(-100, -100)
	btn.pressed.connect(toggle_phone)
	add_child(btn)


# ---------- 手机本体 ----------

func _build_phone() -> void:
	phone = Control.new()
	phone.name = "Phone"
	phone.custom_minimum_size = Vector2(PHONE_W, PHONE_H)
	phone.size = Vector2(PHONE_W, PHONE_H)
	phone.visible = false
	add_child(phone)
	_place_phone(true)

	var panel := PanelContainer.new()
	panel.set_anchors_preset(Control.PRESET_FULL_RECT)
	panel.add_theme_stylebox_override("panel", _glass(Color(0.1, 0.13, 0.22, 0.72), 36, Color(1, 1, 1, 0.55)))
	phone.add_child(panel)

	var margin := MarginContainer.new()
	margin.add_theme_constant_override("margin_left", 14)
	margin.add_theme_constant_override("margin_right", 14)
	margin.add_theme_constant_override("margin_top", 10)
	margin.add_theme_constant_override("margin_bottom", 12)
	panel.add_child(margin)

	var root := VBoxContainer.new()
	root.add_theme_constant_override("separation", 8)
	margin.add_child(root)

	# 状态栏
	var status := HBoxContainer.new()
	status_time = _label("--:--", 15, Color.WHITE)
	status.add_child(status_time)
	var spacer := Control.new()
	spacer.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	status.add_child(spacer)
	status.add_child(_label("5G  ▂▄▆  电量 86%", 12, Color(1, 1, 1, 0.85)))
	root.add_child(status)

	# 呼出控制栏的把手
	var handle := Button.new()
	handle.name = "ControlHandle"
	handle.text = "⌄  控制栏"
	handle.add_theme_font_size_override("font_size", 13)
	handle.add_theme_color_override("font_color", Color(1, 1, 1, 0.9))
	handle.add_theme_stylebox_override("normal", _glass(Color(1, 1, 1, 0.16), 14))
	handle.add_theme_stylebox_override("hover", _glass(Color(1, 1, 1, 0.28), 14))
	handle.add_theme_stylebox_override("pressed", _glass(Color(1, 1, 1, 0.4), 14))
	handle.pressed.connect(toggle_control_bar)
	root.add_child(handle)

	desktop = _build_desktop()
	root.add_child(desktop)

	app_page = _build_app_page()
	app_page.visible = false
	root.add_child(app_page)

	# 底部手势条（点按回桌面/收起）
	var home := Button.new()
	home.text = "━"
	home.add_theme_font_size_override("font_size", 14)
	home.add_theme_color_override("font_color", Color(1, 1, 1, 0.8))
	home.add_theme_stylebox_override("normal", _glass(Color(1, 1, 1, 0.1), 10))
	home.add_theme_stylebox_override("hover", _glass(Color(1, 1, 1, 0.22), 10))
	home.pressed.connect(_on_home)
	root.add_child(home)

	# 控制栏是悬浮覆盖层，展开不挤桌面
	control_bar = _build_control_bar()
	control_bar.position = Vector2(12, 84)
	control_bar.size = Vector2(PHONE_W - 24, 0)
	phone.add_child(control_bar)


func _build_desktop() -> VBoxContainer:
	var box := VBoxContainer.new()
	box.name = "Desktop"
	box.add_theme_constant_override("separation", 10)
	box.size_flags_vertical = Control.SIZE_EXPAND_FILL

	# 时钟 + 天气组件
	var widget := PanelContainer.new()
	widget.add_theme_stylebox_override("panel", _glass(Color(1, 1, 1, 0.18), 22))
	var wv := VBoxContainer.new()
	clock_label = _label("--:--", 40, Color.WHITE)
	wv.add_child(clock_label)
	wv.add_child(_label("维港 24°C 晴 · NOVA OS", 13, Color(1, 1, 1, 0.85)))
	widget.add_child(wv)
	box.add_child(widget)

	# 应用网格
	var grid := GridContainer.new()
	grid.name = "AppGrid"
	grid.columns = 4
	grid.add_theme_constant_override("h_separation", 8)
	grid.add_theme_constant_override("v_separation", 8)
	for app in APPS:
		grid.add_child(_app_icon(app[0], app[1], app[2]))
	box.add_child(grid)

	var fill := Control.new()
	fill.size_flags_vertical = Control.SIZE_EXPAND_FILL
	box.add_child(fill)

	# Dock
	var dock := PanelContainer.new()
	dock.add_theme_stylebox_override("panel", _glass(Color(1, 1, 1, 0.2), 24))
	var dh := HBoxContainer.new()
	dh.alignment = BoxContainer.ALIGNMENT_CENTER
	dh.add_theme_constant_override("separation", 14)
	for name in DOCK:
		for app in APPS:
			if app[0] == name:
				dh.add_child(_app_icon(app[0], app[1], app[2], true))
	dock.add_child(dh)
	box.add_child(dock)
	return box


func _app_icon(app_name: String, glyph: String, color: Color, dock_icon := false) -> VBoxContainer:
	var cell := VBoxContainer.new()
	cell.add_theme_constant_override("separation", 2)
	var btn := Button.new()
	btn.name = "App_" + app_name
	btn.text = glyph
	btn.custom_minimum_size = Vector2(50, 50)
	btn.add_theme_font_size_override("font_size", 22)
	btn.add_theme_color_override("font_color", Color.WHITE)
	var c := color
	c.a = 0.82
	btn.add_theme_stylebox_override("normal", _glass(c, 15, Color(1, 1, 1, 0.35)))
	btn.add_theme_stylebox_override("hover", _glass(c.lightened(0.18), 15, Color(1, 1, 1, 0.6)))
	btn.add_theme_stylebox_override("pressed", _glass(c.darkened(0.12), 15, Color(1, 1, 1, 0.6)))
	btn.pressed.connect(open_app.bind(app_name))
	cell.add_child(btn)
	if not dock_icon:
		var cap := _label(app_name, 11, Color(1, 1, 1, 0.92))
		cap.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		cell.add_child(cap)
	return cell


func _build_app_page() -> VBoxContainer:
	var box := VBoxContainer.new()
	box.name = "AppPage"
	box.add_theme_constant_override("separation", 8)
	box.size_flags_vertical = Control.SIZE_EXPAND_FILL
	var head := HBoxContainer.new()
	var back := Button.new()
	back.name = "BackButton"
	back.text = "‹ 返回"
	back.add_theme_font_size_override("font_size", 14)
	back.add_theme_color_override("font_color", Color.WHITE)
	back.add_theme_stylebox_override("normal", _glass(Color(1, 1, 1, 0.16), 12))
	back.add_theme_stylebox_override("hover", _glass(Color(1, 1, 1, 0.3), 12))
	back.pressed.connect(close_app)
	head.add_child(back)
	app_title = _label("", 20, Color.WHITE)
	head.add_child(app_title)
	box.add_child(head)
	var panel := PanelContainer.new()
	panel.add_theme_stylebox_override("panel", _glass(Color(1, 1, 1, 0.14), 20))
	panel.size_flags_vertical = Control.SIZE_EXPAND_FILL
	app_body = _label("", 15, Color(1, 1, 1, 0.94))
	app_body.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	panel.add_child(app_body)
	box.add_child(panel)
	return box


# ---------- 呼出控制栏 ----------

func _build_control_bar() -> PanelContainer:
	var panel := PanelContainer.new()
	panel.name = "ControlBar"
	panel.add_theme_stylebox_override("panel", _glass(Color(0.12, 0.16, 0.26, 0.9), 22, Color(1, 1, 1, 0.4)))
	panel.visible = false
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 6)
	box.add_child(_label("控制栏 · 次要功能都在这", 12, Color(1, 1, 1, 0.8)))
	var grid := GridContainer.new()
	grid.name = "ControlGrid"
	grid.columns = 4
	grid.add_theme_constant_override("h_separation", 6)
	grid.add_theme_constant_override("v_separation", 6)
	for item in CONTROL_ITEMS:
		toggles[item] = item in ["Wi-Fi", "移动数据", "定位"]
		var btn := Button.new()
		btn.name = "Toggle_" + item
		btn.custom_minimum_size = Vector2(62, 40)
		btn.add_theme_font_size_override("font_size", 11)
		btn.pressed.connect(_on_toggle.bind(item))
		toggle_buttons[item] = btn
		_refresh_toggle(item)
		grid.add_child(btn)
	box.add_child(grid)
	# 亮度条
	var bright := HBoxContainer.new()
	bright.add_child(_label("亮度", 12, Color(1, 1, 1, 0.85)))
	var slider := HSlider.new()
	slider.name = "Brightness"
	slider.min_value = 0
	slider.max_value = 100
	slider.value = 70
	slider.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	bright.add_child(slider)
	box.add_child(bright)
	panel.add_child(box)
	return panel


func _on_toggle(item: String) -> void:
	toggles[item] = not toggles[item]
	_refresh_toggle(item)


func _refresh_toggle(item: String) -> void:
	var btn: Button = toggle_buttons[item]
	var on: bool = toggles[item]
	btn.text = item + ("\n开" if on else "\n关")
	btn.add_theme_color_override("font_color", Color.WHITE if on else Color(1, 1, 1, 0.75))
	btn.add_theme_stylebox_override("normal",
		_glass(Color(0.25, 0.6, 1.0, 0.75) if on else Color(1, 1, 1, 0.14), 13, Color(1, 1, 1, 0.35)))
	btn.add_theme_stylebox_override("hover",
		_glass(Color(0.35, 0.68, 1.0, 0.85) if on else Color(1, 1, 1, 0.26), 13, Color(1, 1, 1, 0.5)))
	btn.add_theme_stylebox_override("pressed",
		_glass(Color(0.2, 0.5, 0.9, 0.85) if on else Color(1, 1, 1, 0.36), 13, Color(1, 1, 1, 0.5)))


# ---------- 行为 ----------

func toggle_phone() -> void:
	phone_open = not phone_open
	hint_label.text = "维港风云 · 按 P 收起手机" if phone_open else "维港风云 · 按 P 呼出手机"
	if phone_open:
		phone.visible = true
		_place_phone(true)
		var tw := create_tween()
		tw.tween_property(phone, "position", _phone_pos(false), 0.32) \
			.set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	else:
		var tw := create_tween()
		tw.tween_property(phone, "position", _phone_pos(true), 0.26) \
			.set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_IN)
		tw.tween_callback(func() -> void: phone.visible = false)


func toggle_control_bar() -> void:
	control_open = not control_open
	control_bar.visible = control_open
	if control_open:
		control_bar.position = Vector2(12, 92)
		control_bar.size = Vector2(PHONE_W - 24, control_bar.get_combined_minimum_size().y)


func open_app(app_name: String) -> void:
	for app in APPS:
		if app[0] == app_name:
			current_app = app_name
			app_title.text = app_name
			app_body.text = app[3]
			desktop.visible = false
			app_page.visible = true
			return


func close_app() -> void:
	current_app = ""
	app_page.visible = false
	desktop.visible = true


func _on_home() -> void:
	if current_app != "":
		close_app()
	elif control_open:
		toggle_control_bar()
	else:
		toggle_phone()


func _phone_pos(hidden: bool) -> Vector2:
	var vp := get_viewport_rect().size
	var x := vp.x - PHONE_W - 36.0
	var y := vp.y - PHONE_H - 28.0
	if hidden:
		y = vp.y + 20.0
	return Vector2(x, y)


func _place_phone(hidden: bool) -> void:
	phone.position = _phone_pos(hidden)


func _update_clock() -> void:
	var t := Time.get_time_dict_from_system()
	var s := "%02d:%02d" % [t.hour, t.minute]
	if status_time:
		status_time.text = s
	if clock_label:
		clock_label.text = s


# ---------- 工具 ----------

func _glass(color: Color, radius: int, border := Color(1, 1, 1, 0.0)) -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.bg_color = color
	sb.corner_radius_top_left = radius
	sb.corner_radius_top_right = radius
	sb.corner_radius_bottom_left = radius
	sb.corner_radius_bottom_right = radius
	if border.a > 0.0:
		sb.border_color = border
		sb.border_width_left = 1
		sb.border_width_top = 1
		sb.border_width_right = 1
		sb.border_width_bottom = 1
	sb.shadow_color = Color(0, 0, 0, 0.28)
	sb.shadow_size = 6
	sb.shadow_offset = Vector2(0, 3)
	sb.content_margin_left = 10
	sb.content_margin_right = 10
	sb.content_margin_top = 8
	sb.content_margin_bottom = 8
	return sb


func _label(text: String, size: int, color: Color) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.add_theme_color_override("font_shadow_color", Color(0, 0, 0, 0.35))
	l.add_theme_constant_override("shadow_offset_x", 1)
	l.add_theme_constant_override("shadow_offset_y", 1)
	return l


func _capture_preview() -> void:
	await get_tree().process_frame
	toggle_phone()
	await get_tree().create_timer(0.5).timeout
	await get_tree().process_frame
	var img := get_viewport().get_texture().get_image()
	var err := img.save_png("res://preview_desktop.png")
	toggle_control_bar()
	await get_tree().process_frame
	await get_tree().process_frame
	img = get_viewport().get_texture().get_image()
	err = img.save_png("res://preview.png")
	print("CAPTURE err=", err, " size=", img.get_size())
	get_tree().quit(0 if err == OK else 1)
