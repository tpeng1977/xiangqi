# 将任意 WAV 转为标准 22050Hz 单声道 16bit PCM WAV
# 用法: python convert_wav.py [输入.wav] [输出.wav]
import wave, array, sys, os

src = sys.argv[1] if len(sys.argv) > 1 else "jiang.wav"
dst = sys.argv[2] if len(sys.argv) > 2 else "jiang_fixed.wav"

w = wave.open(src, 'rb')
nch, sw, rate, nframes = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
raw = w.readframes(nframes)
w.close()
print("src: ch=%d sw=%d rate=%d nframes=%d" % (nch, sw, rate, nframes))

# 解码为 int16 列表
if sw == 2:
    a = array.array('h'); a.frombytes(raw)
    if sys.byteorder == 'big': a.byteswap()
    samples = list(a)
else:
    a = array.array('B', raw)
    samples = [(b - 128) * 256 for b in a]

# 混为单声道
if nch == 2:
    mono = [(samples[i] + samples[i+1]) // 2 for i in range(0, len(samples) - 1, 2)]
else:
    mono = samples

# 线性插值重采样到 22050
target_rate = 22050
if rate != target_rate:
    n_out = int(len(mono) * target_rate / rate)
    step = rate / target_rate
    out = []
    for i in range(n_out):
        pos = i * step
        i0 = int(pos)
        i1 = min(i0 + 1, len(mono) - 1)
        frac = pos - i0
        out.append(int(mono[i0] * (1 - frac) + mono[i1] * frac))
    mono = out

# 写标准 WAV (PCM 16bit mono 22050)
out_data = array.array('h', [max(-32768, min(32767, v)) for v in mono])
if sys.byteorder == 'big': out_data.byteswap()
w2 = wave.open(dst, 'wb')
w2.setnchannels(1); w2.setsampwidth(2); w2.setframerate(target_rate)
w2.writeframes(out_data.tobytes())
w2.close()
print("out: rate=%d len=%d samples -> %s (%.1f KB)" % (target_rate, len(mono), dst, os.path.getsize(dst)/1024.0))
