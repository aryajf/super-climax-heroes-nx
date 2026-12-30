#!/usr/bin/env bash
# Gambar ulang rekaman frame (`shot`, lihat shots.h) menjadi PNG:
#   tools/tests/pc-run/shot2png.sh FRAME.shot [KELUARAN.png] [lebar]
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
bin=${PCRUN_OUT:-$HOME/nx-sch/pc/bin}/replay
mkdir -p "$(dirname "$bin")"
if [ ! -x "$bin" ] || [ "$here/replay.cpp" -nt "$bin" ]; then
    g++ -O2 -std=gnu++20 -Wall "$here/replay.cpp" -lEGL -lGL -o "$bin"
fi
out=${2:-${1%.*}.png}
LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe "$bin" "$1" "$1.ppm"
python3 - "$1.ppm" "$out" "${3:-0}" <<'P'
import sys
from PIL import Image
p = Image.open(sys.argv[1]); w = int(sys.argv[3])
if w: p = p.resize((w, p.height * w // p.width), Image.LANCZOS)
p.save(sys.argv[2])
P
rm -f "$1.ppm"
