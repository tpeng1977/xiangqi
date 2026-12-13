# 生成 sound_jiang.h: 将 WAV 转成 C 字节数组
# 用法: python gen_jiang.py [输入.wav] [输出.h]
import sys
src = sys.argv[1] if len(sys.argv) > 1 else "jiang_fixed.wav"
dst = sys.argv[2] if len(sys.argv) > 2 else "sound_jiang.h"

data = open(src, 'rb').read()
assert data[:4] == b'RIFF' and data[8:12] == b'WAVE', "not a wav"

with open(dst, 'w', encoding='ascii') as f:
    f.write('// auto-generated "jiang" voice sound (22050Hz mono 16bit PCM)\n')
    f.write('#pragma once\n')
    f.write('static const unsigned char jiang_wav[] = {\n')
    for i in range(0, len(data), 12):
        f.write('  ' + ', '.join('0x%02X' % b for b in data[i:i+12]) + ',\n')
    f.write('};\n')
    f.write('static const unsigned int jiang_wav_len = %u;\n' % len(data))
print("bytes=%d -> %s" % (len(data), dst))
