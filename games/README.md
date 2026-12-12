# 游戏合集（源码）

本仓库收录 2026-11-20 前后制作的几款安卓游戏的**文本源码**。APK 二进制、签名密钥（keystore）、构建产物不在仓库内，APK 另行单独提供。

## 项目一览

### 1. extraction-web/ — 《撤离行动 / EXTRACTION》网页版 0.1.0–0.3.0
- 技术栈：HTML/CSS/JavaScript + Three.js，安卓 WebView 外壳（`app/src/main/assets/index.html`）
- 玩法：第一人称搜打撤、仓库格子、市场、联络人、任务、改枪、医疗状态
- 构建：用 Android Studio 打开根目录，或手动 `aapt2 → javac → d8 → zipalign → apksigner`（需 JDK 17、Android SDK 34）
- 第三方库：`three.min.js` 为 Three.js（MIT 许可证，https://threejs.org）

### 2. extraction-native-java/ — 《撤离行动》原生 Java 版 0.4.0
- 技术栈：Java + OpenGL ES 2.0 自写引擎，无 WebView
- 玩法：GTA 式开放世界街区、可开门建筑、驾驶、小地图、通缉星、送货/接人任务、仓库/联络人/市场
- 构建：JDK 17 + Android SDK 34，手动管线或 Gradle（见各 README）

### 3. nova-engine/ — NOVA ENGINE / CGTE（C++ 原生引擎）0.3–0.9.9
- 技术栈：C++17 + NDK + OpenGL ES 3.0 引擎核心（渲染/物理/骨骼动画/真实模糊折射液态玻璃），Java 层做中文界面与存档（JNI 混合）
- 版本：0.3 首个可编译 APK；0.4 合并《撤离行动》第一人称玩法；0.5 GTA 全套（商店/车库/昼夜/五星通缉）；0.6 设置键、陀螺仪、灵敏度、纹理画质、GTA 式封面
- 构建：JDK 17 + Android SDK 35 + NDK r27c + CMake，手动管线 `cmake → aapt2 → javac → d8 → zipalign → apksigner`
- 子目录 `nova_engine_0.2_original/`：用户最初提供的 0.2 原始工程（ChatGPT 生成，未编译版），仅作历史参考

### 4. wei-gang-feng-yun/ — 《维港风云》1.0.0
- CGTE 引擎正式版：香港开放世界、剧情序章+5章多结局、地图补完六片

### 5. nova-os-phone/ — NOVA OS 手机 0.1.4–0.1.8
- 技术栈：HTML/CSS/JS 桌面 UI + 安卓 WebView（`com.nova.os`），不是真虚拟安卓/ROM
- 功能：仿桌面、浏览器、文件、计算器、相机、YouTube 网页入口（0.1.5）
- 构建：JDK 17 + Android SDK 34 + Gradle 8.5

## 说明
- 仓库只含 UTF-8 文本源码；`.apk/.so/.dex/.zip/.jar/.keystore/.png/.jpg/.wav` 等二进制已排除。
- 签名密钥不在仓库内，自行构建时请用自己的 debug keystore。
- 所有程序化纹理/音效均由代码生成，无第三方素材；如后续引用 CC0 素材，将在对应目录注明来源与许可证。
- 适配参考机：华为 Nova 7 Pro（JER-AN20，麒麟 985，1080×2340）。
