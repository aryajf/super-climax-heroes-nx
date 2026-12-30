#!/usr/bin/env bash
# Build Kamen Rider Super Climax Heroes (SKHJAF) untuk Switch, dari disc milik sendiri.
#
#   tools/build.sh [opsi]
#
#   --disc DIR        folder disc hasil ekstrak (default output/switch/<game>/disc)
#   --nx DIR          checkout toolkit (default ~/nx-sch, lihat tools/setup-wsl.sh)
#   --jobs N          kompilasi paralel (default 5; tiap shard butuh ~1-2 GB RAM)
#   --stage DIR       susun folder kartu SD di DIR/switch/<game>/
#   --skip-translate  hanya build ulang, tanpa menerjemahkan lagi
#   --no-build        berhenti sesudah menerjemahkan
#   --profile-build   build yang menghitung cabang kode, hanya untuk dilatih di
#                     PC (tools/tests/pc-run); dipakai PGO pada build berikutnya
#
# Hasil: <nx>/super-climax-heroes-nx/build/super-climax-heroes-nx.nro. Proyek
# disalin dari switch/super-climax-heroes-nx/ di repo ini; kode hasil
# terjemahan hanya ada di mesin ini dan tidak pernah di-commit.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/.." && pwd)
name=super-climax-heroes-nx
template="$repo/switch/$name"
DOL_SHA256=283f6fbafdebaa0c62a1cf00ff87a03185d0457f28e24bce85407e526d28e684

usage() { sed -n '2,18p' "$0" | sed 's/^# \{0,1\}//'; exit 2; }
disc=$repo/output/switch/$name/disc
NX_ROOT=$HOME/nx-sch
jobs=5
stage=
translate=1
build=1
profile_build=0
while [ $# -gt 0 ]; do
    case $1 in
        --disc) disc=$2; shift 2 ;;
        --nx) NX_ROOT=$2; shift 2 ;;
        --jobs) jobs=$2; shift 2 ;;
        --stage) stage=$2; shift 2 ;;
        --skip-translate) translate=0; shift ;;
        --no-build) build=0; shift ;;
        --profile-build) profile_build=1; shift ;;
        *) usage ;;
    esac
done

export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
export DEVKITA64=$DEVKITPRO/devkitA64
export PATH=$HOME/.dotnet:$PATH DOTNET_ROOT=$HOME/.dotnet
export DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
# (NU1903: YamlDotNet 15.1.2 punya celah yang diumumkan; toolkit menjadikan
# peringatannya error. Di sini ia hanya membaca recomp.yml kita sendiri.)
export WarningsNotAsErrors=${WarningsNotAsErrors:-NU1903} NuGetAudit=false
tools=$NX_ROOT/libdol-nx/tools
game=${NX_ROOT:?}/$name

[ -x "$tools/wiinx-build" ] || { echo "toolkit tidak ada di $NX_ROOT: jalankan tools/setup-wsl.sh" >&2; exit 1; }
[ -f "$disc/sys/main.dol" ] || { echo "$disc bukan folder disc hasil ekstrak (tidak ada sys/main.dol)" >&2; exit 1; }
disc=$(cd "$disc" && pwd)

echo "== verifikasi disc"
read -r game_id revision region title < <(python3 "$tools/wiinx-read-boot" "$disc/sys/boot.bin")
[ "$game_id" = SKHJAF ] || { echo "ini bukan Kamen Rider Super Climax Heroes (SKHJAF), tapi $game_id" >&2; exit 1; }
sha=$(sha256sum "$disc/sys/main.dol" | cut -d' ' -f1)
[ "$sha" = "$DOL_SHA256" ] || { echo "main.dol berbeda dari yang diuji ($sha)" >&2; exit 1; }
echo "   $game_id rev $revision ($region), main.dol cocok"

# Gambar menu, splash, ikon dan font menu, bila bahannya lebih baru
art="$template/native/sch_menu_art.bin"
for f in "$here/make-art.py" "$repo"/assets/main-menu.png "$repo"/assets/logo.png "$repo"/assets/splashscreen.jpg \
         "$repo"/assets/cover-art.png "$template/native/sch_menu_text.inc" "$template/nro.ini"; do
    if [ ! -f "$art" ] || [ "$f" -nt "$art" ]; then
        echo "== gambar menu dan splash"
        python3 "$here/make-art.py"
        break
    fi
done

echo "== proyek di $game"
mkdir -p "$game/native" "$game/lean"
# Hanya file yang isinya berubah: menyalin ulang file yang sama memperbarui
# mtime dan memicu kompilasi ulang yang tidak perlu.
sync_file() {
    if ! cmp -s "$1" "$2"; then cp "$1" "$2"; echo "   diperbarui: ${2#$game/}"; fi
}
for f in recomp.yml game.toml bindings.json globals.json .gitignore nro.ini link_libraries.txt; do
    sync_file "$template/$f" "$game/$f"
done
[ ! -f "$template/icon.jpg" ] || sync_file "$template/icon.jpg" "$game/icon.jpg"
for f in "$template"/native/*.cpp "$template"/native/*.inc; do
    [ -f "$f" ] || continue
    sync_file "$f" "$game/native/$(basename "$f")"
done
for f in "$template"/lean/*.h; do sync_file "$f" "$game/lean/$(basename "$f")"; done

# Berkas yang ikut ke dalam NRO lewat .incbin (gambar menu, paket shader): ada
# berkas *_path.inc yang menyebut tempatnya. .incbin bukan dependensi yang
# dilihat build, jadi sumbernya disentuh bila isinya berubah.
embed() {  # sumber nama-di-proyek makro berkas-inc sumber-cpp
    if [ ! -f "$1" ]; then echo "   tanpa $(basename "$1")" >&2; return 0; fi
    if ! cmp -s "$1" "$game/native/$2"; then
        cp "$1" "$game/native/$2"; touch "$game/native/$5"; echo "   diperbarui: native/$2"
    fi
    local text; text=$(printf '#define %s "%s"' "$3" "$game/native/$2")
    [ "$(cat "$game/native/$4" 2>/dev/null)" = "$text" ] || printf '%s\n' "$text" >"$game/native/$4"
}
embed "$template/native/sch_menu_art.bin" sch_menu_art.bin SCH_MENU_ART_FILE sch_menu_art_path.inc sch_menuart.cpp
embed "$template/seed-shaders.pack" sch_seed.pack SCH_SEED_FILE sch_seed_path.inc sch_seedshaders.cpp
[ "$(readlink "$game/disc" 2>/dev/null)" = "$disc" ] || ln -sfn "$disc" "$game/disc"

if [ ! -f "$game/functions.map" ]; then
    echo "== peta fungsi (wiinx-refresh-map)"
    python3 "$tools/wiinx-refresh-map" "$game"
fi

# Binding yang dicari dan diverifikasi manual (bindings.manual.json) di atas
# hasil pemindai: SDK game ini (Des 2009) lebih baru dari sebagian signature.
python3 - "$game/bindings.json" "$template/bindings.manual.json" <<'PY'
import json, sys
path, manual_path = sys.argv[1], sys.argv[2]
bindings = json.load(open(path))
changed = 0
for name, address in json.load(open(manual_path)).items():
    if address is None:  # null: binding pemindai yang tidak boleh dipakai
        changed += bindings.pop(name, None) is not None
        continue
    for k in [k for k, v in bindings.items() if v.upper() == address.upper() and k != name]:
        del bindings[k]
        print(f"   {address}: {k} diganti {name}")
    if bindings.get(name) != address:
        bindings[name] = address
        changed += 1
if changed:
    with open(path, "w") as out:
        json.dump(bindings, out, indent=1, sort_keys=True)
        out.write("\n")
    print(f"   {changed} binding manual dipasang")
PY
cmp -s "$game/bindings.json" "$template/bindings.json" || cp "$game/bindings.json" "$template/bindings.json"

if [ "$translate" = 1 ]; then
    echo "== terjemahkan PowerPC -> C++"
    "$tools/wiinx-translate" "$game" --threads 4
else
    "$tools/wiinx-make-globals" "$game/globals.json" "$game/guest_globals.new"
    if ! cmp -s "$game/guest_globals.new" "$game/native/guest_globals.cpp"; then
        cp "$game/guest_globals.new" "$game/native/guest_globals.cpp"; echo "   diperbarui: native/guest_globals.cpp"
    fi
fi

# Kode terjemahan ditulis ulang ke bentuk yang lebih ramping (lean/guest_lean.h)
echo "== rampingkan kode terjemahan"
python3 "$here/lean-shards.py" "$game/generated/build_shards/base_common" "$game/lean_orig" --jobs 6
[ "$build" = 1 ] || { echo "== berhenti sebelum kompilasi (--no-build)"; exit 0; }

echo "== build NRO"
# -O2 jauh lebih kecil dari -O3 (thread game dibatasi cache instruksi), tanpa
# kait per panggilan (patch 0011) dan tanpa uji tanda/isi NaN (patch 0012).
shard_flags="-O2 -g0 -DWIINX_NO_CALL_HOOK -DWIINX_HOST_NAN -fno-caller-saves -freorder-blocks-algorithm=simple"
# PGO: 1) --profile-build, 2) mainkan di tools/tests/pc-run dan tulis profil
# dengan `profile <DIR>` ke $game/profile, 3) build biasa memakainya.
profile="$game/profile"
if [ "$profile_build" = 1 ]; then
    shard_flags="$shard_flags -fprofile-generate=$profile -fprofile-update=single -fno-profile-values"
    stage=
elif [ -n "$(ls "$profile" 2>/dev/null | head -1)" ]; then
    python3 "$here/gcda-summary.py" "$profile"
    shard_flags="$shard_flags -fprofile-use=$profile -fprofile-correction -fprofile-partial-training -Wno-missing-profile -Wno-coverage-mismatch"
    shard_flags="$shard_flags -fno-unroll-loops -fno-peel-loops -fno-tracer -fno-split-loops -fno-unswitch-loops -fno-tree-vectorize"
fi
WIINX_SHARD_FLAGS=${WIINX_SHARD_FLAGS:-$shard_flags} \
    "$tools/wiinx-build" "$game" --skip-translate --jobs "$jobs"
nro=$game/build/$name.nro
[ -f "$nro" ] || { echo "tidak ada NRO" >&2; exit 1; }

if [ -n "$stage" ]; then
    # Satu folder untuk semuanya: sdmc:/switch/<game>/{.nro, disc/, system/, ...}
    out=$stage/switch/$name
    mkdir -p "$out/system/bootstrap"
    cp "$nro" "$out/"
    cp "$NX_ROOT/libdol-nx/data/dsp/dsp_coef.bin" "$out/system/dsp_coef.bin"
    # Berkas NAND pertama kali (set shared2/wc24 Dolphin); tanpa ini runtime
    # berhenti di "Unable to initialize managed NAND".
    cp -r "$NX_ROOT/libdol-nx/data/wii/shared2" "$out/system/bootstrap/"
    [ ! -f "$template/splash.rgba" ] || cp "$template/splash.rgba" "$out/"
    [ ! -f "$repo/assets/main-menu.mp3" ] || cp "$repo/assets/main-menu.mp3" "$out/"
    # Sertifikat untuk UPDATE GAME (libcurl memeriksa GitHub dengannya)
    if [ ! -f "$template/cacert.pem" ]; then
        curl -fsSL -o "$template/cacert.pem" https://curl.se/ca/cacert.pem ||
            echo "   cacert.pem tidak terunduh: UPDATE GAME tidak akan jalan" >&2
    fi
    [ ! -f "$template/cacert.pem" ] || cp "$template/cacert.pem" "$out/system/cacert.pem"
    [ -f "$out/disc/sys/main.dol" ] || echo "   salin juga folder disc: $disc -> $out/disc" >&2
    [ -f "$out/textures.pak" ] || echo "   textures.pak belum ada (tools/build-textures.sh): tekstur asli yang dipakai" >&2
    # (game kedua, boleh tidak ada: popup menyebutnya belum terpasang)
    [ -f "$out/disc-mod/sys/main.dol" ] || echo "   tanpa disc-mod: extract-disc.ps1 -Name disc-mod -SkipVerify dengan ISO mod" >&2
    [ -f "$out/textures-mod.pak" ] || echo "   tanpa textures-mod.pak (tools/build-textures.sh --mod)" >&2
    echo "== kartu SD disusun di $out"
fi
echo
echo "$nro"
