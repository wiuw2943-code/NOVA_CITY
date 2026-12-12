# NOVA CITY — 开源游戏合集

一个初中生在手机上构思、由 AI 辅助开发的安卓游戏与系统源码合集，全部免费开源（MIT 许可证）。

## 项目一览

| 目录 | 项目 | 说明 |
|---|---|---|
| `games/extraction-web/` | 《撤离行动 / EXTRACTION》网页版 | HTML/JS + Three.js，第一人称搜打撤，安卓 WebView 外壳 |
| `games/extraction-native-java/` | 《撤离行动》原生 Java 版 | Java + OpenGL ES 2.0 自写引擎，GTA 式开放世界街区 |
| `games/nova-engine/` | NOVA ENGINE | C++17 + NDK + OpenGL ES 3.0 原生引擎（渲染/物理/骨骼动画/液态玻璃 UI），含 0.2 原始工程存档 |
| `games/wei-gang-feng-yun/` | 《维港风云》1.0.0 | CGTE 引擎正式版游戏，香港开放世界+剧情多结局 |
| `games/nova-os-phone/` | NOVA OS 手机 0.1.8 | HTML/CSS/JS 内置小系统，安卓 WebView 外壳，液态玻璃+组件中心+自绘 SVG 图标 |

每个子目录内有中文 README，含玩法、版本历史和构建方法。

## 构建

- JDK 17、Android SDK 34/35，NOVA ENGINE 另需 NDK r27c + CMake
- 各项目可用 Android Studio / Gradle 打开，或按子目录 README 的手动管线构建
- 仓库不含 APK、签名密钥和构建产物；自行构建请用自己的 debug keystore

## 说明

- 程序化纹理/音效均由代码生成，无第三方素材；`three.min.js` 为 Three.js（MIT，https://threejs.org）
- 适配参考机：华为 Nova 7 Pro（麒麟 985，1080×2340）
- 版本按从老到新逐个提交：引擎 0.7→0.9.9、游戏《维港风云》1.0.0、手机 NOVA OS 0.1.6→0.1.8；0.9.9.1 无源码备份包跳过（其修复已含在 1.0.0）

## 许可证

MIT，见 [LICENSE](LICENSE)。
