#!/usr/bin/env bash
# Fungsi tile_too_tall dari patch 0027 (diambil dari pohon toolkit) terhadap aturan deko3d, untuk semua tinggi
# 1-4096 dan kedua format: petak level 0 harus sama dengan yang dipakai calcLevelOffset, dan hanya berubah bila perlu.
set -euo pipefail
nx=${NX_ROOT:-$HOME/nx-sch}; tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
{ echo '#include <cstdint>
#include <cstdio>
enum DkImageFormat { DkImageFormat_RGBA8_Unorm, DkImageFormat_RGBA_BC7_Unorm };'
  sed -n '/^bool tile_too_tall/,/^}/p' "$nx/libdol-nx/src/platform/gpu/dk_resources_switch.cpp"
  cat <<'C'
// dk_image.cpp, apa adanya
unsigned pick(unsigned g) { return g >= 16 ? 4 : g >= 8 ? 3 : g >= 4 ? 2 : g >= 2 ? 1 : 0; }
unsigned adjust(unsigned shift, unsigned unit, unsigned dim) {
  if (!shift) return 0;
  unsigned x = unit << (shift - 1);
  if (x >= dim) while (--shift) { x >>= 1; if (x < dim) break; }
  return shift;
}
int main() {
  int wrong = 0, fixed = 0, broken = 0;
  for (int f = 0; f < 2; ++f) for (unsigned h = 1; h <= 4096; ++h) {
    const unsigned rows = f ? (h + 3) / 4 : h, theirs = pick((rows + rows / 2 + 7) / 8), counted = adjust(theirs, 8, rows);
    uint32_t mine = 99; const bool changed = tile_too_tall(DkImageFormat(f), h, &mine);
    broken += theirs != counted; fixed += changed;
    if (mine != counted || changed != (theirs != counted) || adjust(mine, 8, rows) != mine) ++wrong;
  }
  std::printf("%d tinggi salah di deko3d, %d diperbaiki, %d keliru\n", broken, fixed, wrong);
  return wrong != 0;
}
C
} >"$tmp/t.cpp"
g++ -std=c++17 -Wall -O1 "$tmp/t.cpp" -o "$tmp/t" && "$tmp/t"
