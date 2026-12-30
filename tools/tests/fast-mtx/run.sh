#!/usr/bin/env bash
# Bandingkan lean/fast_mtx.h dengan aritmetika native toolkit (qemu-aarch64).
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
aarch64-linux-gnu-g++ -std=c++20 -O2 -static -ffp-contract=off -I"$here/../../../switch/super-climax-heroes-nx" -o "$out/check" "$here/check.cpp"
qemu-aarch64 "$out/check"
