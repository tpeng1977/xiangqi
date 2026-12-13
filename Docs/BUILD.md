# 构建与环境说明（BUILD）

本文档说明如何获取工具链、编译本项目，以及各构建目标的意义。

---

## 1. 环境要求

| 项 | 要求 |
| --- | --- |
| 操作系统 | Windows（Win10/Win11 均可） |
| 编译器 | MinGW-w64 g++（支持 C++17，建议 GCC ≥ 12） |
| 构建工具 | GNU make（MSYS2 自带 `make`；MinGW 发行版通常提供 `mingw32-make`） |
| 运行时 | **无需安装任何额外运行时**：构建时已静态链接 libgcc/libstdc++/libwinpthread，产物仅依赖 Windows 系统 DLL（GDI+/User32/winmm/UCRT），可直接双击运行 |

### 1.1 获取工具链（MSYS2 推荐）

1. 安装 [MSYS2](https://www.msys2.org/)。
2. 在 MSYS2 终端安装 UCRT64 工具链：

```bash
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-make
```

3. 将 `C:\msys64\ucrt64\bin` 加入系统 PATH，即可在 PowerShell / CMD 中使用 `g++` 与 `mingw32-make`。

---

## 2. Makefile 用法

项目根目录提供 `Makefile`（GNU make 语法）。

### 2.1 MSYS2 终端

```bash
make            # 构建全部（gui + test + bench + soundtest + endgame_check）
make gui        # 仅构建 xiangqi.exe
make test       # 仅构建 test.exe
make bench      # 仅构建 bench.exe
make sound-test # 仅构建 soundtest.exe
make endgame-check # 仅构建 endgame_check.exe
make run        # 构建并运行游戏
make test-run   # 构建并运行规则/AI 自检
make bench-run  # 构建并运行性能基准
make sound-run  # 构建并运行音效单元验证
make eg-check   # 构建并运行残局自检（14 局）
make clean      # 清理所有构建产物
```

### 2.2 Windows PowerShell / CMD

MinGW 的 make 名为 `mingw32-make`：

```powershell
mingw32-make all
mingw32-make test-run
mingw32-make eg-check
mingw32-make clean
```

### 2.3 增量构建

Makefile 以 `app.cpp`/`test.cpp`/`bench.cpp`/`soundtest.cpp`/`endgame_check.cpp`/`xiangqi.hpp`/`endgames.hpp`/`sound_jiang.h` 为依赖，修改任一源文件后重新 `make` 只会重编受影响的产物。

---

## 3. 手动编译命令

### 3.1 游戏本体（xiangqi.exe）

```bash
g++ -std=c++17 -O2 -static -static-libgcc -static-libstdc++ \
    -Wall -Wextra -mwindows \
    -finput-charset=UTF-8 -fwide-exec-charset=UTF-16LE \
    app.cpp -o xiangqi.exe \
    -lgdiplus -lgdi32 -luser32 -lole32 -luuid -lwinmm
```

参数说明：

| 参数 | 作用 |
| --- | --- |
| `-std=c++17` | 启用 C++17 |
| `-O2` | 优化级别（AI 搜索性能敏感） |
| `-static -static-libgcc -static-libstdc++` | **静态链接运行时库**（libgcc/libstdc++/libwinpthread），产物不依赖 MSYS2 的 DLL，可脱离开发环境直接双击运行 |
| `-Wall -Wextra` | 开启常规警告 |
| `-mwindows` | GUI 子系统：不弹出控制台窗口 |
| `-finput-charset=UTF-8` | 源码按 UTF-8 读取（含中文字符串字面量） |
| `-fwide-exec-charset=UTF-16LE` | 宽字符串按 UTF-16LE 编码输出 |
| `-lgdiplus -lgdi32 -luser32 -lole32 -luuid -lwinmm` | 链接 GDI+/GDI/User32/OLE（GDI+ 需要）/winmm（音效） |

> **不要移除 `-mwindows`**，否则运行时会同时弹出控制台黑窗。
> **不要移除 `-finput-charset=UTF-8`**，否则源码中的中文字面量可能乱码。
> **不要移除 `-static -static-libgcc -static-libstdc++`**：否则 `xiangqi.exe` 会动态依赖
> `libstdc++-6.dll`、`libgcc_s_seh-1.dll`、`libwinpthread-1.dll`（MSYS2 私有 DLL），
> 在未安装 MSYS2 的机器上双击会提示“缺少 DLL”。本项目的 Makefile 已内置这些静态标志。

### 3.2 规则自检（test.exe）

```bash
g++ -std=c++17 -O2 -static -static-libgcc -static-libstdc++ -Wall -Wextra test.cpp -o test.exe -I.
```

运行：`./test.exe`，输出全部断言通过即正常。

### 3.3 性能基准（bench.exe）

```bash
g++ -std=c++17 -O2 -static -static-libgcc -static-libstdc++ -Wall -Wextra bench.cpp -o bench.exe -I.
```

运行：`./bench.exe`，输出 6 档棋力 AI 首着耗时与节点数。

### 3.4 音效单元验证（soundtest.exe）

```bash
g++ -std=c++17 -O2 -static -static-libgcc -static-libstdc++ -Wall -Wextra soundtest.cpp -o soundtest.exe -lwinmm
```

运行：`./soundtest.exe`，验证 6 种音效（落子/吃子/将军人声/红胜/黑胜/和棋）的 WAV 数据格式并实际播放测试。

### 3.5 残局自检（endgame_check.exe / eg_solve.exe / eg_danger.exe）

```bash
g++ -std=c++17 -O2 -static -static-libgcc -static-libstdc++ -Wall -Wextra endgame_check.cpp -o endgame_check.exe -I. -lwinmm
g++ -std=c++17 -O2 -static -static-libgcc -static-libstdc++ -Wall -Wextra eg_solve.cpp -o eg_solve.exe -I. -lwinmm
g++ -std=c++17 -O2 -static -static-libgcc -static-libstdc++ -Wall -Wextra eg_play.cpp -o eg_play.exe -I.
g++ -std=c++17 -O2 -static -static-libgcc -static-libstdc++ -Wall -Wextra eg_danger.cpp -o eg_danger.exe -I.
```

- `./endgame_check.exe`：逐局校验 14 局残局——摆法合法性、红先连照必杀（最短 7~13 层）、惊险局专项（黑先手 1 层杀、静着即死、首着唯一）、真实对弈判红胜，输出 `OK/不达标` 与末行汇总。
- `./endgame_check.exe boards`：只打印每局 ASCII 棋盘，供 `verify_endgames.ps1` 取期望布局。
- `./eg_solve.exe 8`：审计 `endgames.hpp` 并打印每局最短杀层数与主变；`./eg_solve.exe 局面.txt` 审计文件中的候选局面；`./eg_solve.exe gen 车马 5 6` 生成"红先必杀"候选局面。
- `./eg_danger.exe scan 局面.txt 14 3`：对残局文件逐局做惊险度分析（黑方先手杀层、静着死亡率、成杀首着数）；`./eg_danger.exe gend2 4 RHC 13 7 3 9000` 用固定闷杀壳生成候选。
- `./eg_play.exe 40 3 3`：逐局连走 40 回合（红/黑都用 3 档），每一步都检查全盘棋子是否仍在规则允许的点上（将帅九宫、士 5 斜点、象 7 象位、兵卒行界），并列举该方合法着法核对落点。
- `powershell -File ./verify_endgames.ps1`：逐局启动 GUI、点开残局弹窗、选中该局、截图，按交叉点取色核对棋子位置与阵营（脚本内部 `Add-Type -ReferencedAssemblies System.Drawing` 需 Windows PowerShell 5.1，pwsh 7 下会报 `System.Drawing.Common` 缺失）。

---

## 4. 编译产物

| 产物 | 类型 | 用途 |
| --- | --- | --- |
| `xiangqi.exe` | GUI 程序 | 游戏本体 |
| `test.exe` | 控制台程序 | 规则/AI 自检（39 项断言） |
| `bench.exe` | 控制台程序 | AI 性能基准 |
| `soundtest.exe` | 控制台程序 | 音效单元验证 |
| `endgame_check.exe` | 控制台程序 | 残局自检（合法性 + 必杀证明 + 惊险度 + 终局判定） |
| `eg_solve.exe` | 控制台程序 | 残局审计 / 连照杀求解 / 候选生成 |
| `eg_danger.exe` | 控制台程序 | 惊险残局分析（黑先手威胁、静着死亡率）/ 闷杀壳生成 |

---

## 5. 常见编译问题

**Q：找不到 `-lgdiplus`？**
A：确认编译器为 MinGW-w64（MSYS2 包）。旧版 MinGW（如 TDM 精简版）可能缺失 GDI+ 导入库，请换用 MSYS2 工具链。

**Q：`make` 不是内部或外部命令？**
A：MSYS2 下用 `make`；Windows PowerShell 下用 `mingw32-make`。确认 `C:\msys64\ucrt64\bin` 在 PATH 中。

**Q：编译出现中文乱码警告？**
A：确认命令行包含 `-finput-charset=UTF-8`，且源文件以 UTF-8（无 BOM）保存。

**Q：`-Wall -Wextra` 有警告但不影响构建？**
A：本项目保持 0 警告；若出现警告请确认使用的是最新源码（`make clean` 后重新构建）。

**Q：双击 xiangqi.exe 提示“缺少 libstdc++-6.dll / libgcc_s_seh-1.dll”？**
A：该 exe 是用**未加静态标志**的旧命令编译的（动态依赖 MSYS2 运行时）。请使用含
`-static -static-libgcc -static-libstdc++` 的命令或直接 `mingw32-make all` 重新构建。
可用 `objdump -p xiangqi.exe` 检查 DLL 依赖：纯净产物只含 gdiplus.dll、KERNEL32.dll、
api-ms-win-crt-*、USER32.dll、WINMM.dll 等系统 DLL。

**Q：`-static-libwinpthread` 报 unrecognized option？**
A：UCRT64 工具链不支持该独立标志，`-static` 会一并静态链接 winpthread（std::thread 依赖），无需单独指定。

---

## 6. Git 忽略

仓库根目录的 `.gitignore` 已忽略：

- 编译产物（`*.exe`、`*.o`、`*.obj`、`*.a`、`*.lib`）；
- 测试/运行输出（`*.log`、`test_result.txt`、`bench_result.txt`、`click_debug.txt`）；
- 截图、临时图片与音频（`*.png`、`*.wav` 等）；
- 诊断临时文件与 IDE 目录（`.vs/`、`.vscode/` 等）。

提交代码时只需跟踪源文件（`.cpp`/`.hpp`）、`Makefile`、`.gitignore`、`README.md` 与 `Docs/`。
