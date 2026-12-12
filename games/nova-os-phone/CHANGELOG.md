# Changelog

## 0.1.5 (2026-11-15)

- 新增 YouTube 快捷入口：桌面新增 YouTube 图标（红色 ▶），打开后可输入关键词搜索（在系统浏览器中打开 `https://www.youtube.com/results?search_query=…`）或直接打开 YouTube 首页。
- 明确边界：这只是打开 YouTube 的快捷入口，不是内置的 YouTube 应用，也不是 Android 底层 / AOSP 系统应用。NOVA 本身仍是 WebView 原型，YouTube 不允许被 iframe 嵌入，所以视频在系统浏览器里播放。需要联网；在中国大陆访问 YouTube 需要 VPN。
- 版本号升到 0.1.5（`versionCode 6`）。

已知限制：APK 未在真机上测试，YouTube 播放依赖系统浏览器和网络环境。

## 0.1.4 (2026-11-15)

- 修复浏览器面板：去掉内联 onclick 里写坏的正则，改用已有的 `openBrowserUrl()` 校验（只允许 HTTP/HTTPS），不再出现 `https://https://…`。
- 修复文件选择器持久化：`pickDocument()` 加上 `FLAG_GRANT_READ_URI_PERMISSION` 和 `FLAG_GRANT_PERSISTABLE_URI_PERMISSION`，`takePersistableUriPermission()` 才能生效。
- 计算器补上小数点按钮；`.` 每个数字只能输一次；按 `=` 或出现“错误”后再按数字会重新开始；`C` 仍重置为 `0`；仍拒绝非有限结果。
- 修复搜索面板打开空白：打开时立即调用 `renderSearchResults('')`。
- 相机改用 FileProvider：创建临时照片文件 + `EXTRA_OUTPUT` + `file_paths.xml` + Manifest provider 声明，拍完把照片 Uri 回传给页面；`app/build.gradle` 增加 `androidx.core:core:1.12.0` 依赖。
- 构建配置对齐（以代码为准）：`compileSdk 34`、`targetSdk 33`、AGP 8.2.2、Gradle 8.5、JDK 17；`app/build.gradle` 补上 Java 17 `compileOptions`；`settings.gradle` 工程名改为 `NOVA_OS_PHONE`；补上 Gradle 8.5 的 `gradlew`、`gradlew.bat`、`gradle-wrapper.jar`。
- `postSystemNotification()` 改用 `Manifest.permission.POST_NOTIFICATIONS` 常量。
- 版本号升到 0.1.4（`versionCode 5`）。

已知限制：本次只做了静态修复和 JavaScript 语法检查，没有在这台机器上实际编译 APK，也没有真机测试；相机在个别忽略 `EXTRA_OUTPUT` 的相机应用上仍可能不回传照片，需在 Android Studio + 真机上验证。


## 0.1.1-open-source-fix (2026-10-25)

- Improved external browser URL handling and URL validation.
- Added Android system document pickers for files, images, audio, and video.
- Added launchers for the system camera and clock.
- Made the Android back action close the active NOVA panel first.
- Added an online weather page entry point.
- Hardened calculator result handling.
- Added MIT license and contribution guidance.

Known limitations: no embedded browser engine UI, no full media player, no built-in weather API, no full camera preview, and no direct privileged Wi-Fi/brightness controls.

## 0.1.2 Feature Pack
- 新增任务清单（本地保存、完成标记、删除、清理已完成）。
- 新增秒表与倒计时工具。
- 日历增加本地日程添加和删除。
- 备忘录增加清空与文本导出。
- 主题选择保存到本地并在启动时恢复。
- 设置搜索可以筛选设置项；首页搜索入口改为应用搜索。
- 新增隐私中心、本地数据 JSON 备份与清除功能。
- 应用中心提供内置工具快捷入口。


## 0.1.3 — 2026-10-25
- 新增应用内通知中心和 Android 系统通知桥接。
- 音乐/视频面板增加 HTML5 播放控件，支持从系统文件选择器载入 URI。
- 新增会话级应用锁 UI 演示，并清楚标注非安全认证。
- 控制中心/连接状态面板显示 Android 网络与蓝牙有限状态；网页预览标注无法读取系统状态。
- 更新 Android 权限声明、版本号和中文功能边界文档。
- 未声称已完成实机编译或测试。
