# ============================================================
# 中国象棋 (Win32 + GDI+) — Makefile
# 环境: MinGW-w64 / MSYS2 (UCRT64), GNU make
#   在 MSYS2 下使用: make
#   在 Windows PowerShell 下使用: mingw32-make
#
# 目标:
#   make            → 构建全部 (xiangqi.exe + test.exe + bench.exe + soundtest.exe + endgame_check.exe)
#   make gui        → 仅构建 xiangqi.exe (GUI 程序)
#   make test       → 构建 test.exe (规则/AI 自检)
#   make bench      → 构建 bench.exe (AI 性能基准)
#   make sound-test → 构建 soundtest.exe (音效单元验证)
#   make endgame-check → 构建 endgame_check.exe (残局可胜性自检)
#   make match         → 构建 match.exe (自对弈棋力标定/回归)
#   make run        → 构建并运行象棋游戏
#   make test-run   → 构建并运行自检
#   make bench-run  → 构建并运行性能基准
#   make sound-run  → 构建并运行音效单元验证
#   make eg-check   → 构建并运行残局自检
#   make match-run  → 构建并运行棋力标定(默认 lv2 vs lv3, 12 局): make match-run LV=2 VS=3 GAMES=12
#   make clean      → 清理全部构建产物
# ============================================================

CXX      := g++
# 静态链接运行时库(libgcc/libstdc++/libwinpthread 等): 产物只依赖 Windows 系统 DLL, 可直接双击运行
STATIC   := -static -static-libgcc -static-libstdc++
CXXFLAGS := -std=c++17 -O2 $(STATIC)
WARN     := -Wall -Wextra
WINFLAGS := -mwindows -finput-charset=UTF-8 -fwide-exec-charset=UTF-16LE
GUI_LIBS := -lgdiplus -lgdi32 -luser32 -lole32 -luuid -lwinmm

TARGET_GUI  := xiangqi.exe
TARGET_TEST := test.exe
TARGET_BENCH := bench.exe
TARGET_ST   := soundtest.exe
TARGET_EG   := endgame_check.exe
TARGET_MATCH := match.exe
TARGET_EGS   := eg_solve.exe
TARGET_EGP   := eg_play.exe
TARGET_EGD   := eg_danger.exe

# 默认目标: 构建全部
all: gui test bench sound-test endgame-check match eg-solve eg-play eg-danger

eg-danger: $(TARGET_EGD)

gui: $(TARGET_GUI)

test: $(TARGET_TEST)

bench: $(TARGET_BENCH)

sound-test: $(TARGET_ST)

endgame-check: $(TARGET_EG)

match: $(TARGET_MATCH)

eg-solve: $(TARGET_EGS)
eg-play: $(TARGET_EGP)

$(TARGET_GUI): app.cpp xiangqi.hpp sound_jiang.h endgames.hpp
	$(CXX) $(CXXFLAGS) $(WARN) $(WINFLAGS) app.cpp -o $@ $(GUI_LIBS)

$(TARGET_TEST): test.cpp xiangqi.hpp
	$(CXX) $(CXXFLAGS) $(WARN) test.cpp -o $@ -I.

$(TARGET_BENCH): bench.cpp xiangqi.hpp
	$(CXX) $(CXXFLAGS) $(WARN) bench.cpp -o $@ -I.

$(TARGET_ST): soundtest.cpp sound_jiang.h
	$(CXX) $(CXXFLAGS) $(WARN) soundtest.cpp -o $@ -lwinmm

$(TARGET_EG): endgame_check.cpp eg_core.hpp xiangqi.hpp endgames.hpp
	$(CXX) $(CXXFLAGS) $(WARN) endgame_check.cpp -o $@ -I. -lwinmm

$(TARGET_EGS): eg_solve.cpp eg_core.hpp xiangqi.hpp endgames.hpp
	$(CXX) $(CXXFLAGS) $(WARN) eg_solve.cpp -o $@ -I. -lwinmm

$(TARGET_EGP): eg_play.cpp xiangqi.hpp endgames.hpp
	$(CXX) $(CXXFLAGS) $(WARN) eg_play.cpp -o $@ -I.

$(TARGET_MATCH): match.cpp xiangqi.hpp
	$(CXX) $(CXXFLAGS) $(WARN) match.cpp -o $@ -I.

$(TARGET_EGD): eg_danger.cpp eg_core.hpp xiangqi.hpp endgames.hpp
	$(CXX) $(CXXFLAGS) $(WARN) eg_danger.cpp -o $@ -I.

run: $(TARGET_GUI)
	./$(TARGET_GUI)

test-run: $(TARGET_TEST)
	./$(TARGET_TEST)

bench-run: $(TARGET_BENCH)
	./$(TARGET_BENCH)

sound-run: $(TARGET_ST)
	./$(TARGET_ST)

eg-check: $(TARGET_EG)
	./$(TARGET_EG)

eg-play: $(TARGET_EGP)
	./$(TARGET_EGP) 40 3 3

eg-audit: $(TARGET_EGS)
	./$(TARGET_EGS) 8

eg-danger-run: $(TARGET_EG) $(TARGET_EGS) $(TARGET_EGD)
	./$(TARGET_EG) boards > eg_boards.txt
	./$(TARGET_EGS) 14
	./$(TARGET_EGD) scan eg_boards.txt 14 3
	rm -f eg_boards.txt

eg-pixels: $(TARGET_GUI) $(TARGET_EG)
	pwsh -NoProfile -ExecutionPolicy Bypass -File ./verify_endgames.ps1

# 棋力标定: make match-run LV=2 VS=3 GAMES=12
LV ?= 2
VS ?= 3
GAMES ?= 12
match-run: $(TARGET_MATCH)
	./$(TARGET_MATCH) $(LV) $(VS) $(GAMES) 120

clean:
	rm -f $(TARGET_GUI) $(TARGET_TEST) $(TARGET_BENCH) $(TARGET_ST) $(TARGET_EG) $(TARGET_MATCH) $(TARGET_EGS) $(TARGET_EGP) $(TARGET_EGD)
	rm -f *.o *.obj *.log
	rm -f click_debug.txt test_result.txt bench_result.txt st_out.txt

.PHONY: all gui test bench sound-test endgame-check match eg-solve eg-play eg-danger eg-danger-run eg-audit eg-pixels run test-run bench-run sound-run eg-check match-run clean
