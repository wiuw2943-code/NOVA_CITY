class_name PhoneSocial
extends RefCounted
## 游戏内手机社交 feed：原创账号/帖子，事件触发帖子，点赞关注。
var posts: Array = []
var following := {}
func _init() -> void:
	add_post("harbour_daily", "维港今晚有雾，渡轮慢行。", "city")
	add_post("dock_cat", "码头猫又睡在集装箱上了。", "life")
	add_post("neon_walk", "霓虹招牌合集，尖沙咀夜行。", "photo")
func add_post(account: String, text: String, tag: String) -> Dictionary:
	var p := {"account": account, "text": text, "tag": tag, "likes": 0, "id": posts.size()}
	posts.push_front(p)
	return p
func like(id: int) -> int:
	for p in posts:
		if p.id == id:
			p.likes += 1
			return p.likes
	return -1
func follow(account: String) -> void: following[account] = true
func on_world_event(event: String) -> void:
	match event:
		"robbery": add_post("harbour_daily", "尖沙咀刚发生劫案，警方封路。", "news")
		"storm": add_post("harbour_daily", "台风信号升起，市民留在室内。", "weather")
		"race": add_post("neon_walk", "海底隧道口有人飙车被拍。", "video")
