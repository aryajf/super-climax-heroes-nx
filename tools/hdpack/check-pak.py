#!/usr/bin/env python3
"""Bandingkan isi textures.pak dengan PNG asalnya memakai dekoder BC7 milik Pillow.

    python3 tools/hdpack/check-pak.py PAK FOLDER_PNG [jumlah contoh]
"""
import io, math, os, struct, sys
from PIL import Image, ImageChops, ImageStat

pak, folder = sys.argv[1], sys.argv[2]
want = int(sys.argv[3]) if len(sys.argv) > 3 else 60
f = open(pak, 'rb')
magic, images, names, size = struct.unpack('<8sIIQ', f.read(24))
assert magic == b'SCHTEX01' and size == os.path.getsize(pak), 'header atau ukuran salah'
table = [struct.unpack('<QIHHHHI', f.read(24)) for _ in range(images)]
index = [struct.unpack('<76sI', f.read(80)) for _ in range(names)]
keys = [n.rstrip(b'\0').decode() for n, _ in index]
assert keys == sorted(keys) and len(set(keys)) == len(keys), 'nama tidak urut'
files = {os.path.splitext(n)[0].lower(): os.path.join(d, n) for d, _, ns in os.walk(folder) for n in ns}
end, scores = 0, []
for (offset, length, w, h, levels, _, _) in table:
    expect = sum(((max(1, w >> l) + 3) // 4) * ((max(1, h >> l) + 3) // 4) * 16 for l in range(levels))
    assert offset % 4096 == 0 and offset >= end and length == expect, ('tabel', offset, w, h, levels)
    end = offset + length
for i in range(0, names, max(1, names // want)):
    offset, length, w, h, levels, _, _ = table[index[i][1]]
    path = files.get(keys[i])
    if not path:
        continue
    f.seek(offset)
    level0 = f.read(((w + 3) // 4) * ((h + 3) // 4) * 16)
    dds = struct.pack('<4s7I44x', b'DDS ', 124, 0x1007, h, w, len(level0), 0, 1) + \
        struct.pack('<2I4s5I', 32, 4, b'DX10', 0, 0, 0, 0, 0) + struct.pack('<5I', 0x1000, 0, 0, 0, 0) + \
        struct.pack('<5I', 98, 3, 0, 1, 0)
    got = Image.open(io.BytesIO(dds + level0)).convert('RGBA')
    src = Image.open(path)
    if src.mode.startswith('I') or src.size != got.size:
        continue
    ms = ImageStat.Stat(ImageChops.difference(src.convert('RGBA'), got)).rms
    mse = sum(v * v for v in ms) / 4
    scores.append((99.0 if mse == 0 else 10 * math.log10(65025 / mse), keys[i]))
scores.sort()
print(f'{names} nama, {images} gambar, {size / 1048576:.0f} MB; {len(scores)} contoh: PSNR terendah {scores[0][0]:.1f} dB, '
      f'median {scores[len(scores) // 2][0]:.1f} dB')
for s in scores[:4]:
    print('  %.1f dB  %s' % s)
