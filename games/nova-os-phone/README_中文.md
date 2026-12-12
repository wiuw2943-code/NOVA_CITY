# NOVA OS 0.1.5 — 通知与媒体增强版

NOVA OS 是一个 Android 桌面概念原型，采用 HTML/CSS/JavaScript 界面与 Android WebView 容器。它**不是完整的 AOSP 操作系统或 ROM**。

## 本次更新（0.1.5）

- 新增 YouTube 快捷入口：桌面新增 YouTube 图标（红色 ▶），打开后可以输入关键词搜索 YouTube，或直接打开 YouTube 首页，都会在系统浏览器中打开。
- 明确边界：这只是打开 YouTube 的快捷入口，**不是内置的 YouTube 应用，也不是 Android 底层 / AOSP 系统应用**。NOVA 本身仍是 Android WebView 桌面概念原型；YouTube 不允许被 iframe 嵌入页面，所以视频是在系统浏览器里播放的。需要联网；在中国大陆访问 YouTube 需要 VPN。
- 版本号升到 0.1.5（`versionCode 6`）。

> 注意：0.1.5 的 APK 是用手动 aapt2/d8 流程在这台机器上编译的（Gradle 守护进程在此沙盒里跑不起来），没有在真机上测试过。

## 本次修复（0.1.4）

- 修复浏览器面板：去掉内联 onclick 里写坏的正则（它会把 `https://` 再拼成 `https://https://…`），改为调用已有的 `openBrowserUrl()`，用 `new URL()` 校验、只允许 HTTP/HTTPS。
- 修复文件选择器持久化：`pickDocument()` 现在给 `ACTION_OPEN_DOCUMENT` 加上 `FLAG_GRANT_READ_URI_PERMISSION` 和 `FLAG_GRANT_PERSISTABLE_URI_PERMISSION`，`takePersistableUriPermission()` 才能真正生效。
- 计算器补上小数点按钮：按数字键时，`.` 每个数字只能输一次；按 `=` 或出现“错误”后再按数字会重新开始，而不是追加到旧结果上；`C` 仍重置为 `0`；仍拒绝非有限结果。
- 修复搜索面板打开空白：打开搜索面板时立即调用 `renderSearchResults('')`，先显示全部应用，不用等输入。
- 相机改用 FileProvider：拍照前创建临时照片文件并通过 `EXTRA_OUTPUT` 传给系统相机，拍完把照片 Uri 回传给页面（`handleNativeSelection`），照片不再丢失。新增 `AndroidManifest.xml` 的 FileProvider 声明和 `app/src/main/res/xml/file_paths.xml`；`app/build.gradle` 增加 `androidx.core:core:1.12.0` 依赖。
- 构建配置对齐（以代码为准，不再按文档虚构升级）：`compileSdk 34`、`targetSdk 33`、AGP 8.2.2、Gradle 8.5、JDK 17；`app/build.gradle` 补上 Java 17 的 `compileOptions`；`settings.gradle` 的工程名改为 `NOVA_OS_PHONE`（与文件夹一致）；补上 Gradle 8.5 的 `gradlew`、`gradlew.bat` 和 `gradle-wrapper.jar`。
- `postSystemNotification()` 里把字符串 `"android.permission.POST_NOTIFICATIONS"` 改为 `Manifest.permission.POST_NOTIFICATIONS`。

> 注意：本次只做了静态修复和语法检查，没有在这台机器上实际编译 APK，也没有真机测试。仍需在 Android Studio（JDK 17 + SDK Platform 34）里构建并在真机上验证。

## 功能边界

- Wi-Fi 按钮打开系统 Wi-Fi 设置，不会绕过 Android 限制直接静默开关 Wi-Fi。
- 蓝牙通过系统授权/确认流程请求开启；不同 Android 版本和厂商系统行为可能不同。
- 亮度滑块只改变 NOVA 界面的显示效果，不修改全局系统亮度。
- 照片/文件/音频/视频使用 Android 系统选择器，应用只获得用户选择内容的访问权限。
- 相机入口启动系统相机，通过 FileProvider 把照片保存到应用私有图片目录并回传给页面；本版本未实现应用内取景器。个别相机应用可能忽略 `EXTRA_OUTPUT`，那种情况下照片仍可能不回传。
- 音乐/视频面板目前可选择媒体文件，但尚未实现完整媒体解码、播放列表或后台播放服务。
- NOVA 助手的打字回复是本地预设回复，不连接在线 AI 服务。
- YouTube 是快捷入口：在系统浏览器中打开 youtube.com 搜索或首页，不是内置应用；需要联网，在中国大陆需要 VPN。

## 目录结构

- `app/src/main/assets/index.html`：界面与交互代码。
- `app/src/main/java/com/nova/os/MainActivity.java`：Android WebView 容器和原生桥接。
- `app/src/main/AndroidManifest.xml`：应用组件与权限声明。
- `app/build.gradle`、`build.gradle`、`settings.gradle`：Android 构建配置。
- `LICENSE`：MIT 开源许可证。

## 构建要求

- JDK 17
- Android SDK Platform 34
- Android Gradle Plugin 8.2.2，Gradle 8.5（已附带 `gradlew` / `gradlew.bat` / `gradle-wrapper.jar`，可用 `./gradlew assembleDebug` 构建）
- Android 11/12 设备用于安装测试

在支持上述工具链的 Android Studio 或手机端构建工具中打开 `NOVA_OS_PHONE` 文件夹，等待 Gradle 同步后构建 APK。部分手机端 IDE 可能不支持此版本的 Android Gradle Plugin；如果同步失败，请提供完整报错，不能仅凭项目文件保证编译成功。

## 开源发布到 GitHub

本 ZIP 已附带源代码和 MIT 许可证，但**尚未自动发布到任何网站**。要公开托管：

1. 在 GitHub 创建一个新的空仓库，例如 `nova-os-prototype`。
2. 上传 `NOVA_OS_PHONE` 文件夹内的全部文件（包括 `LICENSE`）。
3. 在仓库说明中注明这是 Android WebView 原型，而不是 AOSP ROM。
4. 发布前检查自己添加的图片、字体、图标和第三方依赖是否有再分发许可。

## 贡献

欢迎提交问题和改进。请提供设备型号、Android 版本、复现步骤和完整错误日志。不要在 issue 中公开密码、令牌或个人文件内容。

## 0.1.2 新增功能
- 任务清单、秒表、倒计时。
- 日程本地保存。
- 备忘录导出文本、全部本地数据导出 JSON。
- 主题记忆、设置筛选、隐私说明和本地数据清理。

注意：本地数据保存在 WebView localStorage 中，不会自动云同步；清除应用数据或卸载可能导致数据丢失。


## 0.1.3 通知与媒体增强

- 通知中心：应用内通知记录保存在本地；Android 系统通知通过原生通知通道发送，Android 13+ 需要通知权限。
- 音乐/视频：增加 HTML5 音频/视频控件，Android 系统选择器返回的 URI 会交给播放器；可播放格式取决于 WebView/设备解码器。当前不提供后台播放服务、播放列表或媒体库扫描。
- 应用锁：提供会话级 PIN 遮挡演示；它不是 Android 系统锁屏，不可用于保护敏感数据。
- Wi-Fi/蓝牙状态：APK 中通过 Android 原生接口读取网络传输类型与有限蓝牙状态；网页预览会明确显示无法读取。真正开关仍由系统设置/确认流程完成。

## 真实能力与演示能力区分

| 功能 | 普通网页预览 | Android APK |
|---|---|---|
| 通知中心列表 | 本地演示/本地存储 | 同左；系统通知需用户授权 |
| 音频/视频播放 | 可播放浏览器可访问的媒体 URL | 可选择本机媒体文件并尝试播放，格式受设备限制 |
| 应用锁 | 会话级 UI 演示 | 仍为 UI 演示，不是安全锁 |
| Wi-Fi 状态 | 无法读取真实系统状态 | 读取有限连接状态 |
| 蓝牙状态 | 无法读取真实系统状态 | Android 12+ 可能要求 BLUETOOTH_CONNECT 权限 |
| Wi-Fi/蓝牙开关 | 不可直接控制 | 跳转系统设置或系统确认对话框，不绕过系统限制 |

本版本已进行源码/JavaScript 静态检查和 ZIP 完整性检查，但未在此环境实际编译 APK，也未完成华为设备实机测试。
