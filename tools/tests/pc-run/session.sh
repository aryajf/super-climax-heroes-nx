#!/usr/bin/env bash
# Satu sesi uji PC dengan kartu SD tiruan sendiri:
#
#   tools/tests/pc-run/session.sh NAMA BERKAS_TOMBOL [detik]
#
# Hasil di ~/nx-sch/runs/NAMA: run.log (harness), sd/ (kartu SD, termasuk
# logs/boot.log dan save). Folder itu harus belum ada; KEEP_SD=1 memakai kartu
# SD yang ada (mis. untuk menguji save yang dimuat lagi).
# ELF=... memilih build lain; PCRUN_SLOW memperlambat jam game (bawaan 4).
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
nx=${NX_ROOT:-$HOME/nx-sch}
name=super-climax-heroes-nx
run=$nx/runs/$1
elf=${ELF:-}; [ -n "$elf" ] || elf=$nx/$name/build/libdol-nx-build/WiiCompiled.elf
sd=$run/sd/switch/$name
if [ -d "$run" ] && [ "${KEEP_SD:-0}" != 1 ]; then echo "$run sudah ada" >&2; exit 1; fi
if [ ! -d "$sd" ]; then
    mkdir -p "$sd"
    cp -r "$nx/sd/switch/$name/system" "$sd/"
    for f in disc disc-mod main-menu.mp3 splash.rgba textures.pak textures-mod.pak; do
        [ ! -e "$nx/sd/switch/$name/$f" ] || ln -s "$nx/sd/switch/$name/$f" "$sd/$f"
    done
fi
[ "$2" -ef "$run/pad.txt" ] || cp "$2" "$run/pad.txt"
status=0
PCRUN_SLOW=${PCRUN_SLOW:-4} bash "$here/run.sh" "$elf" "$run/sd" "$run/pad.txt" "${3:-120}" >"$run/run.log" 2>&1 || status=$?
echo "$1: selesai (status $status)"
grep -aE "GAGAL|RUSAK|MACET|sinyal|FATAL|fatal" "$run/run.log" | head -5 || true
tail -n 3 "$run/run.log" | cut -c1-220
