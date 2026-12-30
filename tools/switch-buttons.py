#!/usr/bin/env python3
"""Lembar ikon tombol dari paket HD (gaya Xbox) dengan huruf tombol Switch.

    python3 tools/switch-buttons.py FOLDER_KELUARAN

Paket HD menggambar tombol konfirmasi sebagai "B" dan batal sebagai "A": letak
Xbox. Di Switch letaknya terbalik, jadi hurufnya digambar ulang: a/b/x/y Classic
Controller = A/B/X/Y Switch. TEXTURES_HD sendiri tidak diubah; hasilnya dipasang
ke textures.pak oleh tools/build-textures.sh.
"""
import os, sys
from PIL import Image, ImageDraw, ImageFont

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NAME = 'tex1_256x64_8a99701b7ab442b8_77576eb3a537d9e3_8.png'
FONT = '/mnt/c/Windows/Fonts/bahnschrift.ttf'
DISC, SS = (34, 34, 34, 255), 4
RED, GREEN, YELLOW, BLUE, GREY = (255, 40, 40, 255), (40, 225, 70, 255), (255, 225, 30, 255), (90, 120, 255, 255), (225, 225, 225, 255)
# (tengah x, tengah y, huruf, warna): bulat, diameter 73
ROUND = [(40, 42, 'A', RED), (124, 42, 'B', GREEN), (208, 42, '+', GREY),
         (124, 126, 'X', YELLOW), (208, 126, 'Y', BLUE), (293, 126, '-', GREY)]
# (kotak isi huruf, huruf): bentuk bahunya tetap, isinya diganti
SHOULDER = [((262, 24, 312, 56), 'ZR'), ((536, 22, 586, 54), 'ZL')]


def main():
    sheet = Image.open(os.path.join(REPO, 'TEXTURES_HD', NAME)).convert('RGBA')
    big = Image.new('RGBA', (sheet.width * SS, sheet.height * SS))
    draw = ImageDraw.Draw(big)

    def font(size):
        f = ImageFont.truetype(FONT, size * SS)
        f.set_variation_by_name('Bold')
        return f

    for x, y, text, colour in ROUND:
        ImageDraw.Draw(sheet).rectangle((x - 40, y - 40, x + 40, y + 40), fill=(0, 0, 0, 0))
        draw.ellipse([(x - 36.5) * SS, (y - 36.5) * SS, (x + 36.5) * SS, (y + 36.5) * SS], fill=DISC)
        if text in '+-':
            draw.rounded_rectangle([(x - 21) * SS, (y - 4.5) * SS, (x + 21) * SS, (y + 4.5) * SS], 2 * SS, fill=colour)
            if text == '+':
                draw.rounded_rectangle([(x - 4.5) * SS, (y - 21) * SS, (x + 4.5) * SS, (y + 21) * SS], 2 * SS, fill=colour)
        else:
            draw.text((x * SS, y * SS), text, font=font(62), fill=colour, anchor='mm')
    for (l, t, r, b), text in SHOULDER:
        draw.rectangle((l * SS, t * SS, r * SS, b * SS), fill=sheet.getpixel((l + 1, b)))
        draw.text(((l + r) / 2 * SS, (t + b) / 2 * SS), text, font=font(36), fill=GREY, anchor='mm')
    sheet.alpha_composite(big.resize(sheet.size, Image.LANCZOS))
    os.makedirs(sys.argv[1], exist_ok=True)
    sheet.save(os.path.join(sys.argv[1], NAME))


main()
