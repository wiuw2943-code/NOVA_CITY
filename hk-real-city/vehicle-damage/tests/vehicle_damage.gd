class_name VehicleDamage
extends Node3D
## 车辆损坏系统：health 100 -> 三状态模型切换 + 冒烟 + 爆炸占位。
##
## 用法：把本节点挂到车辆根节点下，三个 GLB 实例分别命名
## Intact / Damaged / Wrecked 作为子节点（或用导出变量指定路径），
## 再放一个 GPUParticles3D 命名 Smoke。撞击时调用 take_damage(amount, dir)。

signal state_changed(new_state: int)
signal exploded

enum State { INTACT, DAMAGED, WRECKED, DESTROYED }

@export var max_health: float = 100.0
@export var intact_path: NodePath = ^"Intact"
@export var damaged_path: NodePath = ^"Damaged"
@export var wrecked_path: NodePath = ^"Wrecked"
@export var smoke_path: NodePath = ^"Smoke"  # GPUParticles3D，可缺省

var health: float
var state: State = State.INTACT
var last_hit_direction: Vector3 = Vector3.ZERO

var _models: Dictionary = {}
var _smoke: GPUParticles3D


func _ready() -> void:
	health = max_health
	_models[State.INTACT] = get_node_or_null(intact_path)
	_models[State.DAMAGED] = get_node_or_null(damaged_path)
	_models[State.WRECKED] = get_node_or_null(wrecked_path)
	_smoke = get_node_or_null(smoke_path) as GPUParticles3D
	_apply_state()


## 受到撞击伤害。hit_direction 为撞击方向（世界空间），预留给变形/冲量用。
func take_damage(amount: float, hit_direction: Vector3 = Vector3.ZERO) -> void:
	if state == State.DESTROYED or amount <= 0.0:
		return
	last_hit_direction = hit_direction
	health = maxf(0.0, health - amount)
	var new_state := _state_for_health(health)
	if new_state != state:
		state = new_state
		_apply_state()
		state_changed.emit(state)
		if state == State.DESTROYED:
			_explode()


func repair(amount: float = -1.0) -> void:
	health = max_health if amount < 0.0 else minf(max_health, health + amount)
	var new_state := _state_for_health(health)
	if new_state != state:
		state = new_state
		_apply_state()
		state_changed.emit(state)


func _state_for_health(h: float) -> State:
	if h <= 0.0:
		return State.DESTROYED
	if h > 60.0:
		return State.INTACT
	if h >= 25.0:
		return State.DAMAGED
	return State.WRECKED


func _apply_state() -> void:
	# DESTROYED 时继续显示 wrecked 残骸
	var shown: State = State.WRECKED if state == State.DESTROYED else state
	for s in _models:
		var node := _models[s] as Node3D
		if node:
			node.visible = (s == shown)
	if _smoke:
		_smoke.emitting = state == State.DAMAGED or state == State.WRECKED
		_smoke.amount_ratio = 1.0 if state == State.WRECKED else 0.45


func _explode() -> void:
	# 占位：接爆炸粒子/音效/冲击波时替换这里
	exploded.emit()
	print("[VehicleDamage] BOOM (placeholder) at ", global_position if is_inside_tree() else position)
