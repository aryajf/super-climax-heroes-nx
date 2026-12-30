#!/usr/bin/env python3
"""Join shader packs (cache/shaders.pack) into the one the NRO carries.

    python3 tools/merge-shader-packs.py switch/super-climax-heroes-nx/seed-shaders.pack <pack> [<pack> ...]

A pack is the tag WXSHPK01, then (key u64, size u32, DKSH) entries. The first
pack that has a key wins, so give the Switch's own pack first. The result holds
shaders made from the game's graphics set-ups: never committed (*.pack is
ignored). tools/build.sh puts it into the NRO when it is there
(native/sch_seedshaders.cpp).
"""
import struct
import sys

TAG = b"WXSHPK01"


def entries(path):
    data = open(path, "rb").read()
    if data[:8] != TAG:
        raise SystemExit("bukan shader pack: " + path)
    at = 8
    while at + 12 <= len(data):
        key, size = struct.unpack_from("<QI", data, at)
        at += 12
        if size == 0 or at + size > len(data):
            break  # (cut off: what came before still counts, as the game reads it)
        yield key, data[at:at + size]
        at += size


def main():
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    out, merged = sys.argv[1], {}
    for path in sys.argv[2:]:
        before = len(merged)
        for key, dksh in entries(path):
            # (pc-run with PCRUN_SHOTS=1 keeps the shader's text there, no real shader)
            if dksh[:4] == b"DKSH" and b"GLSL" not in dksh and b"#version" not in dksh:
                merged.setdefault(key, dksh)
        print("%6d baru dari %s" % (len(merged) - before, path))
    with open(out, "wb") as f:
        f.write(TAG)
        for key, dksh in merged.items():
            f.write(struct.pack("<QI", key, len(dksh)) + dksh)
    print("%6d shader -> %s" % (len(merged), out))


if __name__ == "__main__":
    main()
