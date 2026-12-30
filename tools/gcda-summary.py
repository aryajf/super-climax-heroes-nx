#!/usr/bin/env python3
"""Give .gcda files written by __gcov_info_to_gcda the block GCC needs to use them.

    tools/gcda-summary.py FOLDER

libgcov's writer for systems without files (tools/tests/pc-run, `profile DIR`)
leaves out the OBJECT_SUMMARY block: how many runs, and the largest counter of
the whole program. Without it -fprofile-use reads the file and then drops every
counter without a word. Files that have it are left alone. Prints how many
functions ran, so an empty profile shows.
"""
import glob
import os
import struct
import sys

SUMMARY, FUNCTION, ARCS = 0xA1000000, 0x01000000, 0x01A10000


def blocks(d):
    at = 16  # (magic, version, stamp, checksum)
    while at + 8 <= len(d):
        tag, length = struct.unpack_from("<Ii", d, at)
        if tag == 0:
            return
        yield at, tag, length
        at += 8 + max(length, 0)  # (a negative length: that many bytes of zeros, left out)


files = sorted(glob.glob(os.path.join(sys.argv[1], "*.gcda")))
largest = ran = functions = 0
missing, stale = [], []
for name in files:
    d = open(name, "rb").read()
    if d[:4] != b"adcg":
        sys.exit(f"{name}: bukan .gcda little-endian")
    has = None
    for at, tag, length in blocks(d):
        if tag == SUMMARY:
            has = at
        elif tag == FUNCTION:
            functions += 1
        elif tag == ARCS and length > 0:
            top = max(struct.unpack_from(f"<{length // 8}Q", d, at + 8))
            largest = max(largest, top)
            ran += top > 0
    if has is None:
        missing.append((name, d))
    else:
        stale.append((name, d, has))
for name, d in missing:
    block = struct.pack("<IiII", SUMMARY, 8, 1, min(largest, 0xFFFFFFFF))
    with open(name + ".new", "wb") as f:
        f.write(d[:16] + block + d[16:])
    os.replace(name + ".new", name)
# (gcov-tool merge adds the counts up and leaves the first profile's summary)
fixed = 0
for name, d, at in stale:
    top = struct.pack("<I", min(largest, 0xFFFFFFFF))
    if d[at + 12:at + 16] != top:
        with open(name + ".new", "wb") as f:
            f.write(d[:at + 12] + top + d[at + 16:])
        os.replace(name + ".new", name)
        fixed += 1
print(f"   profil: {len(files)} berkas, {ran} dari {functions} fungsi berjalan, "
      f"hitungan terbesar {largest}, ringkasan ditambahkan ke {len(missing)}, diperbarui di {fixed}")
if files and not ran:
    sys.exit("profil kosong")
