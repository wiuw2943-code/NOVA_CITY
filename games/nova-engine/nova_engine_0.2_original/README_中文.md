# NOVA ENGINE 0.2 — Android 原生 3D 引擎实验版

## 本次升级
- 保留 C++17 / Android NDK / EGL / OpenGL ES 3.0 原生架构。
- 加入 OpenGL ES 3 场景着色器、透视投影和跟随摄像机。
- 加入程序化低多边形人物：头、躯干、手臂、腿和鞋。
- 加入待机呼吸、行走摆臂、腿部交替摆动和跳跃缓动。
- 加入触摸控制：屏幕左侧区域控制移动，右侧触摸触发跳跃。
- 加入液态玻璃风格 HUD：半透明叠层、圆角轮廓、高光边缘和动态光泽扫光。
- 加入帧时间限制，避免切后台或卡顿后模拟步长过大。

## 当前效果与限制
这是可继续开发的引擎演示底座，不是完整 GTA 游戏。人物为程序化几何体，尚未接入骨骼蒙皮、真实动作捕捉、车辆、完整物理碰撞、真实背景模糊或折射后处理。当前玻璃效果是 GPU 着色器绘制的半透明玻璃风格 UI，不应误认为已实现真实屏幕空间折射。

## 构建
需要 JDK 17、Android SDK Platform 35、Android NDK、CMake 3.22.1。建议 Android Studio 使用 Gradle Wrapper（Gradle 8.7）构建：
`gradle :app:assembleDebug`

APK：`app/build/outputs/apk/debug/app-debug.apk`

目标：Android API 26+，OpenGL ES 3.0 设备；ABI：arm64-v8a、armeabi-v7a。需在真实华为设备上测试 GPU 驱动、触控区域和帧率。

## 下一步
1. 真实 framebuffer 后处理：背景模糊、折射采样、色散边缘。
2. 触控摇杆 UI 与多点触控。
3. 相机自由旋转、角色朝向和第三人称控制。
4. 碰撞体、重力、地面检测、跳跃状态机。
5. 骨骼动画、动画混合、车辆控制和资源加载。
