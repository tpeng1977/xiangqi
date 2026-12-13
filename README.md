# 中国象棋 Xiangqi

一款中国象棋游戏，支持人机对弈与双人对弈，提供 **Windows（C++17 + Win32 + GDI+）** 与 **Android（Kotlin 原生）** 两个功能对等的客户端，规则引擎、评估与搜索口径保持一致。

- **Windows 平台**：C++17，MinGW-w64（g++）编译，需系统自带 GDI+，无需安装任何运行库
- **Android 平台**：Kotlin 1.9.24 + Gradle/AGP 8.5.2，minSdk 24，纯 JVM 引擎（无 NDK）
- **Windows 产物**：`xiangqi.exe`（GUI 程序）、`test.exe`（规则自检）、`bench.exe`（性能基准）、`soundtest.exe`（音效验证）、`endgame_check.exe`（残局自检）、`eg_solve.exe`（残局审计/连照杀求解/候选生成）、`eg_danger.exe`（惊险残局分析/生成）
- **Android 产物**：`android/app/build/outputs/apk/` 下的 debug / release APK（详见 [Docs/ANDROID.md](Docs/ANDROID.md)）

![界面预览](deliver_screen.png)

---

## 特性

| 类别 | 说明 |
| --- | --- |
| 对战模式 | 执红（AI 执黑）、执黑（AI 执红）、双人对弈，随时可切换 |
| 棋力等级 | 入门 / 初级 / 进阶 / 高级 / 大师 / 国手，共 6 档（搜索深度 2~6，限时 0.6~8 秒）；低档位在"评分接近最佳"的着法里随机，档位越高搜索越深、随机越少，相邻档位胜率约 60%~80%，梯度平滑 |
| 交互操作 | 点击选子、合法着法高亮、点击落子、走子动画、新对局、悔棋（点在棋子圆盘任意位置均可选中，含圆盘探出棋盘线的部分） |
| 提示功能 | 点"提示"由 AI 计算建议着法，状态栏显示记谱，棋盘上以绿圈 + 连线高亮起点与目标 |
| 经典残局 | 点"残局"弹出选择窗，内置 **14 局**红先杀法练习（双车错/卧槽马/三子归边/双马饮泉/车马争先/车双马/炮镇中宫/车炮兵/四子联攻/车马炮 + 4 局惊险局：背水一战/一线生机/刀锋边缘/绝处逢生），每局都经机器校验"摆法合法 + 红先必杀"，最短杀 7~13 层（4~7 回合）；惊险局按钮带红底"险"角标，**红方必须步步将军，走静着会被黑方一步反杀** |
| 棋规完整 | 全兵种走法、蹩马腿、塞象眼、九宫、过河限制、将帅照面、胜负/困毙/和棋判定 |
| 状态提示 | 当前走棋方、将军警示、走法记录（中式记谱 + 起止坐标 + 吃子，如"马二进三 (7,9)→(6,7)"；列变时直线兵种记"平"、马/相/仕/帅记"进/退"） |
| 音效 | 落子 / 吃子 / 将军（人声喊"将"）/ 终局（红胜·黑胜·和棋三种旋律），运行时合成或嵌入，无需外部文件 |
| 界面 | 木纹渐变棋盘、立体棋子、窗口缩放自动布局（棋子始终与交叉点严格对齐、不出边）、中文标题栏 |

---

## 快速开始

### 运行

直接双击 `xiangqi.exe`，或在命令行运行：

```bash
./xiangqi.exe
```

### 编译（推荐：Makefile）

环境要求：MinGW-w64 / MSYS2（UCRT64）的 `g++` 与 GNU `make`。

```bash
# MSYS2 终端
make                 # 构建全部
make run             # 构建并运行游戏
make test-run        # 构建并运行规则/AI 自检
make bench-run       # 构建并运行性能基准
make sound-run       # 构建并运行音效验证
make eg-check        # 构建并运行残局自检（14 局：合法性 + 红先必杀 + 惊险度 + 终局判定）
make eg-audit        # 打印每局残局的最短杀层数与主变
make eg-danger-run   # 惊险局专项复核：静态最短杀 + 黑先手威胁 + 静着死亡率
make eg-play         # 逐局连走 40 回合，逐步校验棋子是否仍在合法点位
make eg-pixels       # 逐局截图核对棋子摆位（pwsh verify_endgames.ps1）
make clean           # 清理产物
```

在 Windows PowerShell 下使用 `mingw32-make` 代替 `make`：

```powershell
mingw32-make all
```

### 手动编译

```bash
# GUI 程序（-mwindows 隐藏控制台窗口；-static* 静态链接运行时，产物可脱离 MSYS2 直接双击运行）
g++ -std=c++17 -O2 -static -static-libgcc -static-libstdc++ \
    -Wall -Wextra -mwindows \
    -finput-charset=UTF-8 -fwide-exec-charset=UTF-16LE \
    app.cpp -o xiangqi.exe \
    -lgdiplus -lgdi32 -luser32 -lole32 -luuid -lwinmm

# 规则/AI 自检（控制台程序）
g++ -std=c++17 -O2 -static -static-libgcc -static-libstdc++ test.cpp -o test.exe -I.

# AI 性能基准（控制台程序）
g++ -std=c++17 -O2 -static -static-libgcc -static-libstdc++ bench.cpp -o bench.exe -I.

# 音效单元验证（控制台程序）
g++ -std=c++17 -O2 -static -static-libgcc -static-libstdc++ soundtest.cpp -o soundtest.exe -lwinmm

# 残局自检（控制台程序；解释器为 pwsh 时可用 verify_endgames.ps1 做截图核对）
g++ -std=c++17 -O2 -static -static-libgcc -static-libstdc++ endgame_check.cpp -o endgame_check.exe -I. -lwinmm
g++ -std=c++17 -O2 -static -static-libgcc -static-libstdc++ eg_solve.cpp -o eg_solve.exe -I. -lwinmm
g++ -std=c++17 -O2 -static -static-libgcc -static-libstdc++ eg_danger.cpp -o eg_danger.exe -I.
```

> **注意**：`-static -static-libgcc -static-libstdc++` 保证产物**不依赖 MSYS2 的 DLL**
> （libstdc++-6.dll / libgcc_s_seh-1.dll / libwinpthread-1.dll），可直接双击运行。
> 若用旧命令（无静态标志）编译，在未装 MSYS2 的机器上会提示“缺少 DLL”。Makefile 已内置这些标志。

---

## Android 快速开始

Android 工程位于 `android/`，需 Android SDK（platforms `android-34`、build-tools `34.0.0`）与 JDK 17。在 `android/` 目录下：

```powershell
.\gradlew.bat :app:testDebugUnitTest   # JVM 单元测试（规则/AI/残局/悔棋）
.\gradlew.bat :app:assembleDebug       # Debug APK
.\gradlew.bat :app:assembleRelease     # 签名 Release APK
```

- 模式：执红（AI 执黑）/ 执黑（AI 执红）/ 双人；6 档棋力；提示、悔棋、14 局经典残局（含 4 局惊险局）。
- Release 使用独立发布密钥（`keystore/` 与 `keystore.properties` 不入库）；缺失时回退 debug 签名，保证克隆后可构建。
- 架构、签名、测试记录与素材生成脚本见 [Docs/ANDROID.md](Docs/ANDROID.md)。

---

## 目录结构

```
xiangqi/
├── app.cpp          # 界面（Win32 + GDI+）：绘制、交互、音效、布局、提示、残局
├── xiangqi.hpp      # 规则引擎 + AI（Alpha-Beta、迭代加深、Zobrist）
├── endgames.hpp     # 经典残局数据（14 局，后 4 局为"惊险局"）
├── eg_core.hpp      # 残局校验核心：合法性审计 + 连照杀求解 + 通用杀棋搜索（审计/自检/惊险分析共用）
├── sound_jiang.h    # 嵌入的"将"人声音效（22050Hz 单声道 16bit PCM，由 gen_jiang.py 生成）
├── test.cpp         # 规则/AI 自检（39 项断言）
├── bench.cpp        # AI 性能基准（6 档棋力首着耗时）
├── soundtest.cpp    # 音效单元验证（6 种音效数据 + 播放）
├── endgame_check.cpp # 残局自检（合法性 + 必杀证明 + 惊险度 + 终局判定）
├── eg_solve.cpp     # 残局审计工具（求解最短杀、主变；gen 模式生成候选）
├── eg_danger.cpp    # 惊险残局工具（黑先手威胁、静着死亡率、惊险壳生成）
├── eg_play.cpp      # 残局实战校验：连走 40 回合，逐步检查棋子是否仍在合法点位（含 7 个象位）
├── match.cpp        # 自对弈标定/回归工具（两档互下统计胜率，校验无非法着法/吃将）
├── minititle.cpp     # 最小窗口脚手架（调试用，不参与主构建）
├── gui_smoke.ps1    # GUI 单次启动/点击/截图工具
├── verify_endgames.ps1 # 逐局截图核对残局棋子摆位与阵营
├── gen_endgames.ps1 # 由 ASCII 棋盘生成 endgames.hpp（预检象位/士位/九宫）
├── convert_wav.py   # WAV 标准化（→ 22050Hz 单声道 16bit PCM）
├── gen_jiang.py     # 音效素材生成脚本（WAV → sound_jiang.h C 数组，可复现）
├── Makefile         # 构建脚本（Windows / MinGW）
├── android/         # Android（Kotlin）客户端工程，详见 Docs/ANDROID.md
├── .gitignore       # Git 忽略规则
├── README.md        # 本文档
└── Docs/            # 完善的技术文档
    ├── DESIGN.md    # 设计文档（架构、规则、AI、GUI、音效）
    ├── USAGE.md     # 使用指南（玩法、操作、界面说明）
    ├── BUILD.md     # 构建与环境说明
    ├── TESTING.md   # 测试与验证（自检清单、性能、GUI 测试、修复记录）
    └── ANDROID.md   # Android 工程：技术栈、目录、构建、签名、测试记录
```

> 编译产物（`*.exe`）、截图与临时文件均由 `.gitignore` 忽略，不在版本库内。

---

## 测试与基准

- **规则自检**：`make test-run` 运行 39 项断言，覆盖初始走法数、照面将军、蹩马腿、炮架、过河兵（含过河兵卒的横向控制与横吃）、哈希恢复、AI 对弈终局，以及**将帅位置缓存（`syncKings`/`findKing` 回退扫描）、"不得出现吃将着法"、14 局残局的摆法合法性（将帅九宫/士只落九宫斜线点/象只落 7 个合法象位/开局无将军）、4 局惊险局"黑先手即杀、静着即死、首着唯一"**等回归项，全部通过。
- **音效验证**：`make sound-run` 验证 6 种音效（落子/吃子/将军/红胜/黑胜/和棋）的数据格式与播放调用。
- **性能基准**：`make bench-run` 测量 6 档棋力 AI 首着耗时与搜索节点数。
- **残局自检**：`make eg-check` 对 14 局残局做四道硬校验——① 摆法合法性；② **红先必杀证明**（红方每步都将军、黑方任何应着都被杀，求最短层数）；③ 惊险局专项（黑方先手 1 层内即能杀红、不将军的静着几乎全部立即被反杀、第一着只有一种成杀走法）；④ 真实对弈（红方按机器证明的最短杀应着、黑方 AI 应战）走到红胜验证终局链路。实测 14/14 通过，最短杀 7~13 层（4~7 回合）。
- **残局摆位截图核验**：`make eg-pixels`（`verify_endgames.ps1`）逐局启动 GUI、打开残局弹窗、选中该局、截图，再按交叉点取色识别每格是红子/黑子/空，与期望布局逐格比对，实测 14/14 完全一致。
- **棋力标定**：`make match-run`（`match.exe lvA lvB 局数`）让两档 AI 自对弈统计胜率，用于校准难度梯度，并顺带回归"引擎不会产生非法着法、不会出现吃将"。

详见 [Docs/TESTING.md](Docs/TESTING.md)。

---

## 文档导航

- [Docs/DESIGN.md](Docs/DESIGN.md) — 架构、棋盘表示、走法生成、AI 搜索、GUI 绘制、音效设计
- [Docs/USAGE.md](Docs/USAGE.md) — 玩法、操作、界面与常见问题
- [Docs/BUILD.md](Docs/BUILD.md) — 环境要求、Makefile 用法、手动编译
- [Docs/TESTING.md](Docs/TESTING.md) — 测试清单、性能数据、已修复问题记录
- [Docs/ANDROID.md](Docs/ANDROID.md) — Android 工程：技术栈、目录结构、构建、签名、测试记录

---

## 技术概览

- **棋盘表示**：9 列 × 10 行整型数组；红方为正（帅=1…兵=7），黑方为负。
- **走法生成**：逐兵种伪走法生成 → 就地 make/unmake + `inCheck` 过滤出合法走法。
- **AI 搜索**：Alpha-Beta 剪枝 + 迭代加深 + 静态搜索，MVV-LVA 着法排序，限时中断；低难度（1~2 档）在前若干接近走法中随机选着增加变化，Engine 支持注入随机种子（自检/测试用）。
- **局面判定**：Zobrist 哈希判重复局面（三次和棋），无吃子 120 半回合和棋。
- **提示**：异步线程调用 AI 搜索（不阻塞界面），完成后在主窗口绘制绿色圈/连线高亮建议着法。
- **残局**：`endgames.hpp` 内置 14 局红先杀法练习（10 局常规 + 4 局惊险），弹窗（3 列 × 5 行）选择载入；每局由 `eg_core.hpp` 的合法性审计 + 连照杀搜索证明"红先必杀"，惊险局另由 `eg_danger.exe` 证明"黑方先手即杀、红方静着即死"，并由 `verify_endgames.ps1` 逐局截图核对摆位。
- **GUI**：GDI+ 双缓冲绘制；响应式布局根据客户区尺寸重算格子大小与面板位置（格子尺寸公式保证棋子四向不出边）。
- **走法记录**：中式记谱 + 起止坐标 + 吃子标记，走子前生成文本（避免起始格已空导致的记谱错误）。
- **音效**：落子/吃子/终局旋律运行时合成，"将"人声音效嵌入程序，经 `PlaySoundW(SND_MEMORY)` 播放。

---

## 许可

本仓库为个人练习项目，无第三方依赖。可自由使用、修改与分发。
