#!/usr/bin/env python3
"""Tata letak mip deko3d: apakah level sebuah tekstur saling menimpa?

    check.py textures.pak

Meniru dkImageLayoutInitialize, calcLevelOffset dan ImageInfo::fromImageView dari deko3d. Level 0 ditulis dengan
petak setinggi m_tileH, tetapi letak level berikutnya dihitung dengan petak yang sudah diperkecil. Kalau keduanya
berbeda (6-8 baris blok: BC7 setinggi 21-32 piksel), mip menimpa gambar aslinya. create_texture (patch 0027)
memilih petak yang tidak perlu diperkecil.
"""
import collections, struct, sys


def pick(gobs):
    return 4 if gobs >= 16 else 3 if gobs >= 8 else 2 if gobs >= 4 else 1 if gobs >= 2 else 0


def adjust(shift, rows):
    while shift and 8 << (shift - 1) >= rows:
        shift -= 1
    return shift


def rows_of(size, level):
    return (max(1, size >> level) + 3) // 4


def extent(wide, rows, shift):
    """bita terakhir + 1 yang ditulis untuk sebuah level"""
    across = (wide * 16 + 63) // 64
    down = ((rows + 7) // 8 + (1 << shift) - 1) >> shift
    # (GOB terakhir yang benar-benar berisi)
    last = ((down - 1) * across + across - 1 << shift) + ((rows + 7) // 8 - 1) % (1 << shift)
    return (last + 1) * 512


def overlaps(w, h, levels, fixed):
    rows = rows_of(h, 0)
    tile = pick((rows + rows // 2 + 7) // 8)
    if fixed:
        tile = adjust(tile, rows)
    offset = 0
    for level in range(levels):
        r, c = rows_of(h, level), rows_of(w, level)
        written = tile if level == 0 else adjust(tile, r)
        counted = adjust(tile, r)
        size = ((c * 16 + 63) // 64) * ((((r + 7) // 8) + (1 << counted) - 1) >> counted) << (9 + counted)
        if extent(c, r, written) > size:
            return True
        offset += size
    return False


def main():
    f = open(sys.argv[1], 'rb')
    _, images, _, _ = struct.unpack('<8sIIQ', f.read(24))
    sizes = collections.Counter(struct.unpack('<QIHHHHI', f.read(24))[2:5] for _ in range(images))
    for fixed in (False, True):
        bad = {s: n for s, n in sizes.items() if overlaps(*s, fixed)}
        print(('dengan patch 0027' if fixed else 'deko3d apa adanya') + f': {sum(bad.values())} dari {images} gambar rusak',
              sorted(bad.items()))
    return any(overlaps(*s, True) for s in sizes)


sys.exit(main())
