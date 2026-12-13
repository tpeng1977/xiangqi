# 由仓库根目录的 endgames.hpp 生成 Android Kotlin 残局数据 Endgames.kt。
# 用法: python tools/gen_endgames_kt.py [../endgames.hpp] [../app/src/main/java/com/xiangqi/app/engine/Endgames.kt]
import re, sys, os

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, "..", "endgames.hpp")
dst = sys.argv[2] if len(sys.argv) > 2 else os.path.join(
    root, "app", "src", "main", "java", "com", "xiangqi", "app", "engine", "Endgames.kt"
)

text = open(src, encoding="utf-8").read()
text = re.sub(r'/\*.*?\*/', '', text)  # 去掉 /*r0*/ 等行号注释
# 每局: { L"名称", { 90 个数字 }, [true|false] }
blocks = re.findall(r'\{\s*L"([^"]+)"\s*,\s*\{([^}]*)\}\s*(,\s*(true|false))?\s*\}', text)
games = []
for name, nums, _, danger in blocks:
    vals = [int(x) for x in re.findall(r'-?\d+', nums)]
    assert len(vals) == 90, f"{name}: 棋子数={len(vals)} != 90"
    games.append((name, vals, danger == "true"))

lines = []
lines.append("package com.xiangqi.app.engine")
lines.append("")
lines.append("/** 经典残局练习局面（红先），数据与 Windows 版 endgames.hpp 一一对应，经机器校验合法且红先必杀。 */")
lines.append("data class Endgame(val name: String, val board: IntArray, val danger: Boolean)")
lines.append("")
lines.append("object Endgames {")
lines.append("    val all: List<Endgame> = listOf(")
for name, vals, danger in games:
    rows = [",".join(str(v) for v in vals[i:i+9]) for i in range(0, 90, 9)]
    lines.append("        Endgame(")
    lines.append(f"            \"{name}\",")
    lines.append("            intArrayOf(")
    for r in rows:
        lines.append(f"                {r},")
    lines.append("            ),")
    lines.append(f"            danger = {str(danger).lower()}")
    lines.append("        ),")
lines.append("    )")
lines.append("")
lines.append("    val count: Int get() = all.size")
lines.append("}")
lines.append("")

open(dst, "w", encoding="utf-8").write("\n".join(lines))
print(f"generated {len(games)} endgames -> {dst}")
