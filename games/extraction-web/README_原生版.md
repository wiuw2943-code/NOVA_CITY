# 撤离行动 · 自由之城 v0.4.0（原生引擎版）

用户要求（22:23）："都是apk了，还是网页引擎吗？你自己做一个引擎出来。"
本版彻底去掉 WebView / Three.js / HTML，改为**自研原生引擎**：纯 Java + OpenGL ES 2.0。

## 引擎架构（全部自写，无第三方引擎）
- `engine/GameRenderer.java`：GLSurfaceView.Renderer，自写顶点/片段着色器（纹理+Lambert光照+雾效），FPS相机+车辆追逐相机，游戏主循环（玩家/驾驶/行人/车流/警察/任务/射击）
- `engine/Mesh.java`：VBO/IBO 几何（立方体/平面/圆柱/圆锥/球体，位置+法线+UV）
- `engine/TextureGen.java`：程序化贴图（Canvas生成：草地/沥青裂纹油渍/砖墙风化/混凝土/木纹/波纹钢锈蚀/瓦片/人行道/玻璃反光），无图片素材
- `engine/World.java`：开放世界城区（道路网+人行道、16栋可进建筑+中央仓库、道具、车辆、行人、战利品），AABB碰撞，Door实体（铰链动画+碰撞开关），Vehicle街机物理（纯函数可测）
- `SaveManager.java`：原生JSON存档（filesDir/extraction_save.json，saveVersion 4）+ 旧网页存档导入迁移
- `MinimapView.java`：Canvas小地图（道路/玩家箭头/标记点）
- `JoystickView.java`：触屏摇杆
- `MainActivity.java`：原生界面（GTA式主页、仓库格子、联络人、任务、市场、改枪、设置、按键布局编辑、加载屏、HUD），原生自动更新（HttpURLConnection拉version.json）

## 玩法（GTA式开放世界，告别撤离局）
- 自由漫游：步行 + 驾驶（轿车/皮卡/出租车/警车/SUV，上车键进入，油门刹车方向手刹，追逐视角）
- **每扇门都能打开**：17扇门（16栋建筑+仓库大门），靠近按开门键，铰链旋转动画，门内有家具和战利品
- 行人步行、车流环路、通缉星（撞人/误伤加星，警车追逐，被拦罚款，联络人可清星）
- 任务：送货/接送乘客/收集物资/限时到达/送文件，黄色光柱+小地图标记，奖励科恩币
- 死亡在诊所复活（医疗费500），仓库不丢；回主页时背包战利品自动入仓
- 主页：GTA式左侧竖菜单（开始游戏/仓库/联络人/任务/市场/改枪配装/设置/检查更新）+ 城市剪影背景 + 战绩面板 + 加载屏

## 存档说明（重要）
原生代码**读不到**旧 WebView 的 localStorage。首次安装原生版会从默认存档开始；
请在旧版（0.3.0）设置里「导出存档」，把文本粘贴到原生版「设置 → 导入存档」，
科恩币/仓库/武器/配件/战绩/药品/设置/按键布局会全部迁移。之后原生版更新自动保留存档。
同包名+同签名，可直接覆盖安装旧版。

## 操作
- 手机：左摇杆移动（上推=前进），右半屏滑动视角；开火/开镜/跳/开门/上车/搜刮/换弹/切枪/医疗/背包/暂停；驾驶时：油门/刹车/左右/手刹。按键可在设置里拖动编辑。
- 电脑键盘（模拟器）：WASD、E开门、F上车、R换弹、H医疗、1/2/3切枪、Tab背包、Esc暂停，驾驶空格手刹。

## 构建与验证
- 手动管线：javac（android.jar）→ d8 → aapt2 link → zipalign → apksigner（同 ~/workspace/fix_nova/debug.keystore）
- 包名 com.extraction.game，versionName 0.4.0，versionCode 4，minSdk 23，targetSdk 33，OpenGL ES 2.0
- APK 内只有 AndroidManifest.xml + resources.arsc + classes.dex，**没有 index.html / three.min.js / 任何网页文件**，dex 内无 android/webkit 类引用
- 已验证：javac 编译、aapt2 badging、apksigner v1/v2/v3、门/车辆纯逻辑 JVM 测试、存档迁移逻辑模拟测试
- 未在真机测试：无远程安装手段，帧率/触控需 JER-AN20 实测。麒麟985建议均衡档。

## 诚实说明
自研引擎第一版画面是"写实风格化"（程序贴图+简单光照+雾效），达不到 GTA V 的照片级画面；
地图是一个城区（200x200），不是整座城市；射击暂未做墙体遮挡判定；购买的车辆为所有权记录，世界里已有同类可驾驶车辆。
