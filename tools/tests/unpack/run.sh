#!/usr/bin/env bash
# Uji pembuka arsip native terhadap algoritma asli game, memakai semua .fpk di disc.
set -e
here=$(cd "$(dirname "$0")" && pwd)
disc=${1:-$HOME/nx-sch/sd/switch/super-climax-heroes-nx/disc/files/fpack}
g++ -std=c++20 -O2 -I"$here/shim" "$here/unpack.cpp" -o "$HOME/nx-sch/pc/unpack"
"$HOME/nx-sch/pc/unpack" "$(readlink -f "$disc")"
