# Android 版本说明（ANDROID）

本目录（`android/`）是与 Windows C++ 版**功能对等**的 Android 客户端，采用纯 Kotlin 实现，规则引擎、评估与搜索逻辑与 `xiangqi.hpp` / `app.cpp` 一一对应，便于跨端行为保持一致。

---

## 1. 技术栈

| 项 | 选型 |
| --- | --- |
| 语言 | Kotlin 1.9.24 |
| 构建 | Gradle 8.7 + Android Gradle Plugin 8.5.2，JDK 17 |
| 平台 | `minSdk 24`（Android 7.0），`targetSdk / compileSdk 34` |
| UI | 原生 View + Material Components，棋盘自绘（`Canvas`），ViewBinding |
| 异步 | Kotlin Coroutines（`lifecycleScope` + `Dispatchers.Default` 跑 AI/提示，主线程刷新） |
| 引擎 | 纯 JVM Kotlin 移植，无 NDK/JNI 依赖 |
| 测试 | JUnit4 单元测试（JVM 侧），规则/AI/残局/悔棋断言 |

> 引擎与 UI 完全运行在 JVM 上，未复用 C++ 源码；这样在没有 CMake 的环境里也能稳定构建，同时把规则口径集中在 Kotlin 单测里回归。

---

## 2. 目录结构

```
android/
├── settings.gradle.kts        # 模块声明（:app）
├── build.gradle.kts           # 根插件：AGP / Kotlin
├── gradle.properties
├── local.properties            # 本机 SDK 路径（不入库）
├── gradle/wrapper/             # Gradle Wrapper（jar + properties）
├── gradlew.bat
├── keystore.properties         # 发布签名配置（不入库）
├── keystore/                   # 发布密钥库（不入库）
├── app/
│   ├── build.gradle.kts        # 依赖、签名配置、构建类型
│   ├── proguard-rules.pro
│   └── src/
│       ├── main/
│       │   ├── AndroidManifest.xml
│       │   ├── java/com/xiangqi/app/
│       │   │   ├── MainActivity.kt        # 界面绑定、模式/难度/动作、AI 与提示协程
│       │   │   ├── ui/BoardView.kt         # 棋盘自绘：木纹/九宫/河界/棋子/选中/落点/高亮
│       │   │   ├── engine/
│       │   │   │   ├── Move.kt            # 着法（起止坐标 + 被吃子）
│       │   │   │   ├── Board.kt           # 棋盘：走法生成/将军/合法过滤/将帅缓存/Zobrist
│       │   │   │   ├── Engine.kt           # Alpha-Beta + 迭代加深 + 静态搜索 + 限时中断
│       │   │   │   ├── GameController.kt  # 模式/悔棋/提示/残局/终局判定/中式记谱
│       │   │   │   └── Endgames.kt        # 14 局残局数据（由 endgames.hpp 生成）
│       │   │   └── sound/SoundManager.kt   # 运行时合成 PCM 短音/终局旋律 + SoundPool 人声
│       │   └── res/                       # 布局、主题、颜色、字符串、启动图标、人声 raw 资源
│       └── test/java/com/xiangqi/app/engine/EngineTest.kt  # JVM 单元测试
└── tools/
    ├── gen_endgames_kt.py      # endgames.hpp → Endgames.kt 生成脚本
    └── gen_jiang_wav.py        # sound_jiang.h → res/raw/jiang.wav 提取脚本
```

---

## 3. 功能与跨端对等

| 功能 | 说明 |
| --- | --- |
| 对战模式 | 执红（AI 执黑）、执黑（AI 执红）、双人对弈，切换即开新局 |
| 棋力等级 | 入门 / 初级 / 进阶 / 高级 / 大师 / 国手，6 档；深度 2~6，限时 0.6/1.0/1.2/2.6/5.0/8.0 秒；低档位在评分接近的着法中随机 |
| 交互 | 点击选子、合法着法圆点高亮、点击落子、新对局、悔棋（双人退 1 步，人机退 2 步回到自己回合） |
| 提示 | AI 计算建议着法，绿圈 + 连线高亮起点与目标 |
| 经典残局 | 14 局红先杀法（10 常规 + 4 惊险局，带“险”角标），弹窗选择载入 |
| 棋规 | 全兵种走法、蹩马腿、塞象眼、九宫、过河限制、将帅照面；胜负/困毙/三次重复/无吃子 120 半回合和棋 |
| 记谱 | 中式记谱 + 起止坐标 + 吃子标记（直线兵种记“平”，马/相/仕/帅记“进/退”） |
| 音效 | 落子 / 吃子 / 将军（人声“将”）/ 红胜 / 黑胜 / 和棋 |
| 状态 | 当前走棋方、将军警示、滚动走法记录 |

### 引擎要点

- **棋盘表示**：10×9 整型数组，红方正、黑方负；Zobrist 长整型哈希判重复局面。
- **走法生成**：逐兵种伪走法 → 就地 make/unmake + `inCheck` 过滤合法着法。
- **搜索**：Alpha-Beta 剪枝 + 迭代加深 + 静态搜索（quiescence），MVV-LVA 着法排序，按档位限时中断；`Engine(seed=...)` 可注入随机种子供自检/回归复现。
- **将帅缓存**：`kr/kc` 缓存位置，`findKing` 缓存不可信时回退全盘扫描，避免“将帅被吃未判负”。
- **残局**：`Endgames.kt` 由根目录 `endgames.hpp` 经 `tools/gen_endgames_kt.py` 生成，保证两端残局一致。

---

## 4. 构建与测试

环境：Android SDK（platforms `android-34`、build-tools `34.0.0`）、JDK 17。在 `android/` 目录下执行：

```powershell
# JVM 单元测试（规则 / AI / 残局 / 悔棋）
.\gradlew.bat :app:testDebugUnitTest

# Debug 包（applicationId 后缀 .debug）
.\gradlew.bat :app:assembleDebug

# Release 发布包（签名见下节）
.\gradlew.bat :app:assembleRelease
```

产物路径：

- Debug：`app/build/outputs/apk/debug/app-debug.apk`
- Release：`app/build/outputs/apk/release/app-release.apk`

### 安装到设备 / 模拟器

```powershell
adb install -r app\build\outputs\apk\release\app-release.apk
adb shell monkey -p com.xiangqi.app -c android.intent.category.LAUNCHER 1
```

---

## 5. 签名配置

Release 构建使用独立发布密钥（不使用 debug 签名）：

1. `tools/` 同级目录 `keystore/xiangqi-release.jks` 由 `keytool` 生成（RSA 2048，有效期 9125 天）。
2. `keystore.properties` 记录 `storeFile / storePassword / keyAlias / keyPassword`。
3. `app/build.gradle.kts` 在 `signingConfigs.create("release")` 中读取该文件；若文件不存在，Release 回退到 debug 签名，保证仓库克隆后仍可构建。

> **密钥与 `keystore.properties` 已在 `.gitignore` 中排除，不入库。** 发布到应用商店前请更换为自己的密钥库，并妥善保管口令。

### 重新生成密钥库（可选）

```powershell
keytool -genkeypair -v -keystore keystore\xiangqi-release.jks -alias xiangqi `
  -keyalg RSA -keysize 2048 -validity 9125 `
  -storepass <口令> -keypass <口令> -dname "CN=XiangQi, OU=Game, O=XiangQi, L=Xi'an, ST=Shaanxi, C=CN"
```

---

## 6. 测试与验证记录

- **JVM 单元测试**：`testDebugUnitTest` 全部通过，覆盖初始走法数、照面将军、蹩马腿、炮架、过河兵横向控制、哈希恢复、AI 自对弈终局、将帅缓存回退、14 局残局摆法合法性（将帅九宫 / 士斜点 / 象象位 / 开局无将军 / 无吃将着法）、人机悔棋两步回退、双人悔棋一步回退。
- **模拟器实测**（Android 14 / x86_64，1080×2340）：首屏棋盘网格 / 九宫 / 河界正常；选子蓝环 + 落点圆点；落子后 AI 应招、记谱两行、上一步金环；残局弹窗列出 14 局并正确载入摆法；提示给出绿圈连线；执黑模式 AI 先行；Release 包安装启动无崩溃、签名校验通过。
- **回归口径**：Android 记谱、终局判定、悔棋步数与 Windows `app.cpp` 保持一致；两端残局数据由同一源头生成。

---

## 7. 资源与素材生成

- **残局数据**：`python tools/gen_endgames_kt.py`（读取根目录 `endgames.hpp`，输出 `engine/Endgames.kt`）。
- **人声音效**：`python tools/gen_jiang_wav.py`（读取 `sound_jiang.h`，输出 `res/raw/jiang.wav`）。
- 其余落子 / 吃子 / 终局旋律由 `SoundManager` 在运行时合成 PCM，无需外部音频文件。
