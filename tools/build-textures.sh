#!/usr/bin/env bash
# TEXTURES_HD (PNG, format Dolphin) -> textures.pak (BC7) di folder kartu SD.
#
#   tools/build-textures.sh [KELUARAN.pak] [thread]
#   tools/build-textures.sh --buttons [PAK]     hanya pasang ulang ikon tombol Switch
#   tools/build-textures.sh --mod [FOLDER]      paket game mod: "MODS/V11 Textures" -> textures-mod.pak
#
# Cukup sekali; ulangi hanya bila TEXTURES_HD berubah. Hasilnya tidak ikut
# release dan tidak di-commit.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/.." && pwd)
mod=; [ "${1:-}" != --mod ] || { mod=${2:-$repo/MODS/V11 Textures}; set --; }
buttons=0; [ "${1:-}" != --buttons ] || { buttons=1; shift; }
out=${1:-$repo/output/switch/super-climax-heroes-nx/textures.pak}
bin=${HDPACK_BIN:-$HOME/nx-sch/host}
mkdir -p "$bin" "$(dirname "$out")"
if [ ! -x "$bin/hdpack" ] || [ "$here/hdpack/hdpack.cpp" -nt "$bin/hdpack" ]; then
    gcc -O3 -march=native -c "$here/hdpack/bc7enc.c" -o "$bin/bc7enc.o"
    g++ -std=c++20 -O3 -march=native -Wall "$here/hdpack/hdpack.cpp" "$bin/bc7enc.o" -lz -pthread -o "$bin/hdpack"
fi
if [ -n "$mod" ]; then
    # Hanya isi folder itu. Tekstur HD game asli tidak disalin: port mengambil yang tidak ada di sini dari
    # textures.pak sendiri (patch 0039), dan tekstur mod selalu menang.
    # JPG ikut dipakai: diubah ke PNG di folder sementara (paling besar 8x ukuran asli), MODS tidak disentuh
    work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
    cp -rs "$(realpath "$mod")/." "$work/"
    python3 - "$work" <<'P'
import glob, os, re, sys
from PIL import Image
for path in glob.glob(sys.argv[1] + '/**/tex1_*', recursive=True):
    base, kind = os.path.splitext(path)
    size = re.match(r'tex1_(\d+)x(\d+)_', os.path.basename(path))
    if kind.lower() not in ('.jpg', '.jpeg') or not size or os.path.exists(base + '.png'):
        continue
    image = Image.open(path).convert('RGBA')
    limit = tuple(8 * int(n) for n in size.groups())
    if image.width > limit[0] or image.height > limit[1]:
        image = image.resize(limit, Image.LANCZOS)
    image.save(base + '.png')
    os.remove(path)
    print('JPG dipakai:', os.path.basename(path), '->', '%dx%d' % image.size)
# Arena 010 buatan mod: model garis cahaya biru (T_stg_EffectLine_BL00_E) tergambar sebagai garis putus-putus di tanah.
# Tekstur kosong menyembunyikannya, kecuali mod punya gambarnya sendiri.
for name in ('tex1_128x128_a70aed3248988ddb_6',):
    if not glob.glob(sys.argv[1] + '/**/' + name + '.png', recursive=True):
        Image.new('RGBA', (128, 128), (0, 0, 0, 0)).save(sys.argv[1] + '/' + name + '.png')
        print('disembunyikan:', name)
P
    "$bin/hdpack" "$work" "$(dirname "$out")/textures-mod.pak"
    exit 0
fi
[ "$buttons" = 1 ] || nice -n 10 "$bin/hdpack" "$repo/TEXTURES_HD" "$out" ${2:+"$2"}
# ikon tombol paket bergaya Xbox: huruf Switch sebagai gantinya
icons=$(mktemp -d)
python3 "$here/switch-buttons.py" "$icons"
"$bin/hdpack" --replace "$icons" "$out"
rm -r "$icons"
