# 由仓库根目录 sound_jiang.h 提取嵌入的 WAV 字节，写入 Android res/raw/jiang.wav。
import re, sys, os

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, "..", "sound_jiang.h")
dst = sys.argv[2] if len(sys.argv) > 2 else os.path.join(
    root, "app", "src", "main", "res", "raw", "jiang.wav"
)

text = open(src, encoding="utf-8").read()
hexes = re.findall(r'0x([0-9A-Fa-f]{2})', text)
data = bytes(int(h, 16) for h in hexes)
assert data[:4] == b"RIFF" and data[8:12] == b"WAVE", "not a WAV blob"
os.makedirs(os.path.dirname(dst), exist_ok=True)
open(dst, "wb").write(data)
print(f"jiang.wav: {len(data)} bytes -> {dst}")
