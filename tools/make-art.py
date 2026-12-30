#!/usr/bin/env python3
"""Gambar port dari bahan di assets/: menu utama, splashscreen, ikon, dan font menu.

    python3 tools/make-art.py [--preview FOLDER]        (di WSL; butuh python3-pil)

Hasil (tidak di-commit, lihat .gitignore), di switch/super-climax-heroes-nx/:
  native/sch_menu_art.bin   latar menu dan tombol dua bahasa (sch_menuart.cpp)
  native/sch_menu_font.inc  huruf yang dipakai sch_menu_text.inc (sch_portmenu.cpp)
  splash.rgba               splashscreen dengan bar kosong (sch_splash.cpp)
  icon.jpg                  ikon 256x256

Tata letak mengikuti assets/*-reference.png (1672x941), diperkecil ke 1280x720.
tools/build.sh menjalankannya sendiri bila bahannya lebih baru dari hasilnya.
Font diambil dari Windows (Bahnschrift, Segoe UI): --fonts untuk folder lain.
"""
import argparse, os, re, struct, sys
from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter, ImageFont

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GAME = os.path.join(REPO, 'switch', 'super-climax-heroes-nx')
ASSETS = os.path.join(REPO, 'assets')
W, H = 1280, 720
SS = 3  # gambar 3x lalu diperkecil: tepi miring jadi halus

LABELS = {  # urutan dan bahasa seperti di sch_portmenu.cpp
    'en': ['START GAME', 'SETTINGS', 'UPDATE GAME', 'EXIT GAME'],
    'id': ['MULAI GAME', 'PENGATURAN', 'UPDATE GAME', 'KELUAR'],
}
# Popup pilih game (assets/main-menu-popup-reference.png); angkanya sama dengan
# kPopup*, kGameBar*, dan kGameCentre di sch_portmenu.cpp
POPUP = {'en': ('SELECT GAME', 'OK', 'Back'), 'id': ('PILIH GAME', 'OK', 'Kembali')}
GAMES = ['Original', 'Mod']
POPUP_X, POPUP_Y, POPUP_W, POPUP_H = 436, 243, 494, 250
GAME_X, GAME_W, GAME_CENTRE = 56, 382, (102, 167)
MARGIN = 16  # tempat cahaya di sekeliling panel dan pelat


def font(folder, name, size, variation=None):
    f = ImageFont.truetype(os.path.join(folder, name), size)
    if variation:
        f.set_variation_by_name(variation)
    return f


def italic_text(text, f, fill, slant=0.24, spacing=0):
    """Tulisan miring sebagai gambar RGBA, garis dasarnya sama untuk semua huruf."""
    ascent, descent = f.getmetrics()
    height = ascent + descent
    width = int(sum(f.getlength(c) + spacing for c in text)) + height
    mask = Image.new('L', (width, height), 0)
    draw, x = ImageDraw.Draw(mask), height * 0.25
    for c in text:
        draw.text((x, 0), c, font=f, fill=255)
        x += f.getlength(c) + spacing
    mask = mask.transform(mask.size, Image.AFFINE, (1, slant, -slant * height * 0.75, 0, 1, 0), Image.BICUBIC)
    left, _, right, _ = mask.getbbox()
    mask = mask.crop((left, 0, right, height))
    if callable(fill):
        out = fill(mask.size)
    else:
        out = Image.new('RGBA', mask.size, fill)
    out.putalpha(mask)
    return out


def vertical(size, stops):
    """Gradasi atas ke bawah; stops: [(0..1, (r, g, b)), ...]"""
    column = Image.new('RGBA', (1, size[1]))
    for y in range(size[1]):
        t = y / max(size[1] - 1, 1)
        for (a, ca), (b, cb) in zip(stops, stops[1:]):
            if t <= b:
                k = (t - a) / (b - a)
                column.putpixel((0, y), tuple(round(p + (q - p) * k) for p, q in zip(ca, cb)) + (255,))
                break
    return column.resize(size)


def horizontal(size, stops):
    return vertical((size[1], size[0]), stops).transpose(Image.TRANSPOSE)


def polygon_mask(size, points):
    mask = Image.new('L', size, 0)
    ImageDraw.Draw(mask).polygon([(round(x), round(y)) for x, y in points], fill=255)
    return mask


def over(base, colour, mask):
    layer = Image.new('RGBA', base.size, colour)
    layer.putalpha(mask.point(lambda v: v * colour[3] // 255) if len(colour) == 4 else mask)
    base.alpha_composite(layer)


def button(label, chosen, fonts):
    """Satu tombol; sudut kiri atasnya di x = 0, tengahnya di kItemCentre."""
    w, h = 456, 92
    s = SS
    im = Image.new('RGBA', (w * s, h * s), (0, 0, 0, 0))
    mid = h / 2
    f = font(fonts, 'bahnschrift.ttf', (36 if chosen else 31) * s, 'Bold')
    if chosen:
        half, tilt, right = 28, 34, 432
        shape = [(0, mid - half), (right, mid - half), (right - tilt, mid + half), (0, mid + half)]
    else:
        half, tilt, right = 24, 30, max(372, 118 + int(f.getlength(label) / s) + 60)
        shape = [(26 + tilt, mid - half), (right, mid - half), (right - tilt, mid + half), (26, mid + half)]
    big = [(x * s, y * s) for x, y in shape]
    body = polygon_mask(im.size, big)

    # cahaya di sekelilingnya
    glow = body.filter(ImageFilter.GaussianBlur((9 if chosen else 5) * s))
    over(im, (255, 120, 10, 255) if chosen else (0, 0, 0, 190), glow)

    if chosen:
        fill = horizontal(im.size, [(0, (255, 170, 30)), (0.10, (214, 84, 6)), (0.45, (128, 34, 4)), (1, (58, 14, 6))])
        shine = vertical(im.size, [(0, (255, 255, 255)), (0.5, (150, 150, 150)), (1, (70, 70, 70))]).convert('RGB')
        fill = ImageChops.soft_light(fill.convert('RGB'), shine).convert('RGBA')
        edges = [((255, 214, 90, 255), 3.0), ((255, 246, 200, 255), 1.2)]
    else:
        fill = vertical(im.size, [(0, (44, 38, 42)), (0.5, (24, 20, 24)), (1, (12, 9, 12))])
        edges = [((206, 18, 30, 255), 2.4), ((255, 96, 96, 150), 0.8)]
    fill.putalpha(body.point(lambda v: v * 244 // 255))
    im.alpha_composite(fill)

    # garis miring tipis di dalam, seperti pelat logam pada contoh
    stripes = Image.new('L', im.size, 0)
    d = ImageDraw.Draw(stripes)
    for x in range(-h, w + h, 7):
        d.line([(x * s, h * s), ((x + h * 0.6) * s, 0)], fill=26, width=s)
    over(im, (255, 255, 255, 255), ImageChops.multiply(stripes, body))

    # tepi; tombol terpilih menempel ke sisi kiri layar, jadi sisi itu tanpa garis
    line = Image.new('L', im.size, 0)
    d = ImageDraw.Draw(line)
    for colour, thickness in edges:
        d.rectangle([0, 0, *im.size], fill=0)
        loop = big + [big[0], big[1]]
        d.line(loop, fill=255, width=round(thickness * s), joint='curve')
        if chosen and thickness > 2:
            over(im, (255, 130, 10, 255), line.filter(ImageFilter.GaussianBlur(3 * s)))
        over(im, colour, line)

    # ">>"
    size, gap, x0 = (17, 17, 34) if chosen else (14, 14, 62)
    chevrons = Image.new('L', im.size, 0)
    d = ImageDraw.Draw(chevrons)
    for i in range(3 if chosen else 2):
        x = x0 + i * gap
        t = size * 0.62
        d.polygon([(px * s, py * s) for px, py in [
            (x + 5, mid - size), (x + 5 + t, mid - size), (x + 5 + t + size * 0.55, mid), (x + t - 5, mid + size),
            (x - 5, mid + size), (x + size * 0.55, mid)]], fill=255)
    if chosen:
        over(im, (255, 170, 0, 255), chevrons.filter(ImageFilter.GaussianBlur(4 * s)))
        mark = vertical(im.size, [(0, (255, 252, 214)), (0.5, (255, 226, 96)), (1, (255, 150, 10))])
    else:
        mark = vertical(im.size, [(0, (255, 82, 74)), (0.5, (232, 20, 34)), (1, (150, 4, 16))])
    mark.putalpha(chevrons)
    im.alpha_composite(mark)

    # tulisan
    if chosen:
        text = italic_text(label, f, lambda sz: vertical(sz, [(0, (255, 250, 190)), (0.45, (255, 220, 70)), (1, (250, 150, 12))]), spacing=s)
    else:
        text = italic_text(label, f, lambda sz: vertical(sz, [(0, (255, 255, 255)), (0.6, (244, 244, 246)), (1, (190, 190, 198))]), spacing=s)
    box = text.getbbox()
    at = (118 * s, round(mid * s - (box[1] + box[3]) / 2))
    shadow = Image.new('RGBA', im.size, (0, 0, 0, 0))
    shadow.paste((0, 0, 0, 255), (at[0] + s, at[1] + 2 * s), text.getchannel('A'))
    im.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(1.6 * s)))
    im.alpha_composite(text, at)
    return im.resize((w, h), Image.LANCZOS)


def outline(im, points, colour, thickness, glow=None):
    line = Image.new('L', im.size, 0)
    ImageDraw.Draw(line).line(points + points[:2], fill=255, width=round(thickness * SS), joint='curve')
    if glow:
        over(im, glow[0], line.filter(ImageFilter.GaussianBlur(glow[1] * SS)))
    over(im, colour, line)


def metal(im, body, step=7):
    """Garis miring tipis di dalam bentuk, seperti pelat logam pada contoh."""
    stripes = Image.new('L', im.size, 0)
    d, h = ImageDraw.Draw(stripes), im.height
    for x in range(-h, im.width, step * SS):
        d.line([(x, h), (x + h * 0.6, 0)], fill=22, width=SS)
    over(im, (255, 255, 255, 255), ImageChops.multiply(stripes, body))


def shadowed(im, text, at):
    s = SS
    shadow = Image.new('RGBA', im.size, (0, 0, 0, 0))
    shadow.paste((0, 0, 0, 255), (at[0] + s, at[1] + 2 * s), text.getchannel('A'))
    im.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(1.6 * s)))
    im.alpha_composite(text, at)


def white(size):
    return vertical(size, [(0, (255, 255, 255)), (0.6, (244, 244, 246)), (1, (190, 190, 198))])


def popup(title, ok, back, fonts):
    """Panel popup: bingkai perak bersudut potong, judul, dan petunjuk tombol."""
    s, m, w, h = SS, MARGIN, POPUP_W, POPUP_H
    im = Image.new('RGBA', ((w + 2 * m) * s, (h + 2 * m) * s), (0, 0, 0, 0))

    def pt(points):
        return [((x + m) * s, (y + m) * s) for x, y in points]

    def frame(inset, cut=28):
        a, c = inset, cut + inset * 0.4
        return pt([(c + a, a), (w - c - a, a), (w - a, c + a), (w - a, h - c - a),
                   (w - c - a, h - a), (c + a, h - a), (a, h - c - a), (a, c + a)])

    body = polygon_mask(im.size, frame(0))
    over(im, (0, 0, 0, 230), body.filter(ImageFilter.GaussianBlur(7 * s)))
    fill = vertical(im.size, [(0, (60, 14, 20)), (0.24, (34, 14, 18)), (0.28, (28, 22, 26)), (0.7, (17, 13, 16)), (1, (34, 8, 12))])
    fill.putalpha(body.point(lambda v: v * 246 // 255))
    im.alpha_composite(fill)
    metal(im, body)

    # bingkai: perak tebal, celah gelap, lalu garis perak tipis
    outline(im, frame(3), (120, 122, 130, 255), 7)
    outline(im, frame(1.6), (232, 234, 240, 255), 1.6)
    outline(im, frame(6.4), (30, 26, 30, 255), 1.6)
    # sudutnya berpelat perak
    corners = Image.new('L', im.size, 0)
    d = ImageDraw.Draw(corners)
    for fx in (0, 1):
        for fy in (0, 1):
            shape = [(31, 5), (46, 5), (5, 46), (5, 31)]
            d.polygon(pt([(w - x if fx else x, h - y if fy else y) for x, y in shape]), fill=255)
    plate = vertical(im.size, [(0, (214, 216, 224)), (0.5, (110, 112, 120)), (1, (196, 198, 206))])
    plate.putalpha(corners)
    im.alpha_composite(plate)

    # garis merah: atas dan bawah panel, dan di bawah judul
    red = Image.new('L', im.size, 0)
    d = ImageDraw.Draw(red)
    for y, x in ((8, 50), (h - 8, 50), (49, 12)):
        d.line(pt([(x, y), (w - x, y)]), fill=255, width=2 * s)
    over(im, (255, 30, 40, 255), red.filter(ImageFilter.GaussianBlur(3 * s)))
    over(im, (240, 44, 54, 255), red)

    # tiga garis miring di kiri judul
    slashes = Image.new('L', im.size, 0)
    d = ImageDraw.Draw(slashes)
    for i in range(3):
        a = 40 + i * 19
        d.polygon(pt([(a + 19, 16), (a + 31, 16), (a + 11, 41), (a - 1, 41)]), fill=255)
    mark = vertical(im.size, [(0, (255, 70, 66)), (0.2, (214, 16, 30)), (1, (150, 4, 16))])
    mark.putalpha(slashes)
    im.alpha_composite(mark)

    text = italic_text(title, font(fonts, 'bahnschrift.ttf', 29 * s, 'Bold'), white, spacing=s)
    box = text.getbbox()
    shadowed(im, text, (round((w / 2 + 6 + m) * s - text.width / 2), round((29 + m) * s - (box[1] + box[3]) / 2)))

    # (A) OK   (B) Kembali
    f, letter = font(fonts, 'bahnschrift.ttf', 20 * s, 'SemiBold'), font(fonts, 'bahnschrift.ttf', 16 * s, 'Bold')
    parts = [('A', italic_text(ok, f, white)), ('B', italic_text(back, f, white))]
    disc, gap, between = 24, 9, 54
    total = sum(disc + gap + t.width / s for _, t in parts) + between
    x, y = (w - total) / 2, 219
    for name, t in parts:
        circle = Image.new('L', im.size, 0)
        ImageDraw.Draw(circle).ellipse(pt([(x, y - disc / 2), (x + disc, y + disc / 2)]), fill=255)
        over(im, (250, 250, 252, 255), circle)
        ImageDraw.Draw(im).text(pt([(x + disc / 2, y)])[0], name, font=letter, fill=(20, 16, 20, 255), anchor='mm')
        # (tinggi huruf besar, supaya "OK" dan "Kembali" segaris)
        cap = italic_text('OK', f, white).getbbox()
        shadowed(im, t, (round((x + disc + gap + m) * s), round((y + m) * s - (cap[1] + cap[3]) / 2)))
        x += disc + gap + t.width / s + between
    return im.resize((w + 2 * m, h + 2 * m), Image.LANCZOS)


def game_bar(label, chosen, fonts):
    """Satu pilihan di dalam popup."""
    s, m, w, half = SS, MARGIN, GAME_W, 27 if chosen else 25
    im = Image.new('RGBA', ((w + 2 * m) * s, 90 * s), (0, 0, 0, 0))
    mid, inset = 45, 0 if chosen else 2

    def pt(points):
        return [((x + m) * s, y * s) for x, y in points]

    l, r = inset, w - inset
    shape = pt([(l + 17, mid - half), (r - 12, mid - half), (r, mid - half + 13), (r - 14, mid + half), (l, mid + half),
                (l, mid + half - 8)])
    body = polygon_mask(im.size, shape)
    over(im, (255, 130, 10, 220) if chosen else (0, 0, 0, 200), body.filter(ImageFilter.GaussianBlur((7 if chosen else 4) * s)))
    if chosen:
        fill = horizontal(im.size, [(0, (206, 96, 8)), (0.25, (150, 62, 6)), (0.6, (92, 38, 6)), (1, (128, 56, 8))])
    else:
        fill = vertical(im.size, [(0, (64, 60, 66)), (0.5, (36, 32, 38)), (1, (20, 17, 21))])
    fill.putalpha(body.point(lambda v: v * 248 // 255))
    im.alpha_composite(fill)
    metal(im, body)
    if chosen:
        outline(im, shape, (255, 196, 44, 255), 3.4, ((255, 140, 10, 255), 3))
        outline(im, shape, (255, 246, 190, 255), 1.2)
    else:
        outline(im, shape, (132, 132, 142, 255), 2.4)
        outline(im, shape, (212, 212, 220, 255), 0.9)

    chevrons = Image.new('L', im.size, 0)
    d = ImageDraw.Draw(chevrons)
    size = 17
    for i in range(3 if chosen else 2):
        x, t = 36 + i * 14, 9
        d.polygon(pt([(x, mid - size), (x + t, mid - size), (x + t + 10, mid), (x + t, mid + size), (x, mid + size), (x + 10, mid)]), fill=255)
    if chosen:
        over(im, (255, 170, 0, 255), chevrons.filter(ImageFilter.GaussianBlur(4 * s)))
        mark = vertical(im.size, [(0, (255, 252, 214)), (0.5, (255, 232, 120)), (1, (255, 160, 20))])
    else:
        mark = vertical(im.size, [(0, (255, 82, 74)), (0.5, (232, 20, 34)), (1, (150, 4, 16))])
    mark.putalpha(chevrons)
    im.alpha_composite(mark)

    f = font(fonts, 'bahnschrift.ttf', 32 * s, 'Bold')
    text, cap = italic_text(label, f, white, spacing=s), italic_text('O', f, white).getbbox()
    shadowed(im, text, (round((w / 2 + 14 + m) * s - text.width / 2), round(mid * s - (cap[1] + cap[3]) / 2)))
    return im.resize((w + 2 * m, 90), Image.LANCZOS)


def background(version, fonts):
    im = Image.open(os.path.join(ASSETS, 'main-menu.png')).convert('RGB').resize((W, H), Image.LANCZOS).convert('RGBA')

    # sisi kiri bawah digelapkan supaya tombol mudah dibaca
    shade = Image.new('L', (W, H), 0)
    ImageDraw.Draw(shade).polygon([(0, 366), (470, 366), (330, H), (0, H)], fill=165)
    over(im, (26, 0, 4, 255), shade.filter(ImageFilter.GaussianBlur(46)))

    # logo besar menutup logo kecil yang sudah ada di gambar
    logo = Image.open(os.path.join(ASSETS, 'logo.png')).convert('RGBA')
    logo = logo.crop(logo.getbbox())
    lw = 500
    logo = logo.resize((lw, round(logo.height * lw / logo.width)), Image.LANCZOS)
    x, y = W - lw - 6, 713 - logo.height
    back = Image.new('L', (W, H), 0)
    ImageDraw.Draw(back).rectangle([850, 600, W + 60, H + 60], fill=250)
    over(im, (40, 0, 6, 255), back.filter(ImageFilter.GaussianBlur(14)))
    halo = Image.new('L', (W, H), 0)
    halo.paste(logo.getchannel('A'), (x, y))
    over(im, (0, 0, 0, 230), halo.filter(ImageFilter.GaussianBlur(9)))
    im.alpha_composite(logo, (x, y))

    # pita kiri atas: "Port by Javscode v1.0"
    s = SS
    strip = Image.new('RGBA', (400 * s, 60 * s), (0, 0, 0, 0))
    over(strip, (12, 6, 8, 226), polygon_mask(strip.size, [(0, 0), (384 * s, 0), (346 * s, 42 * s), (0, 42 * s)]))
    line = Image.new('L', strip.size, 0)
    ImageDraw.Draw(line).line([(0, 42 * s), (346 * s, 42 * s), (384 * s, 0)], fill=255, width=2 * s)
    over(strip, (255, 40, 48, 255), line.filter(ImageFilter.GaussianBlur(2 * s)))
    over(strip, (255, 92, 92, 255), line)
    slashes = Image.new('L', strip.size, 0)
    for i in range(3):
        a = 300 + i * 17
        ImageDraw.Draw(slashes).polygon([(px * s, py * s) for px, py in [(a + 18, 11), (a + 28, 11), (a + 8, 33), (a - 2, 33)]], fill=255)
    over(strip, (226, 22, 36, 255), slashes)
    text = italic_text(f'Port by Javscode v{version}', font(fonts, 'bahnschrift.ttf', 22 * s, 'SemiBold'), (255, 255, 255, 255))
    box = text.getbbox()
    strip.alpha_composite(text, (20 * s, round(22 * s - (box[1] + box[3]) / 2)))
    im.alpha_composite(strip.resize((400, 60), Image.LANCZOS))
    im.putalpha(255)
    return im


def splash(fonts):
    im = Image.open(os.path.join(ASSETS, 'splashscreen.jpg')).convert('RGB').resize((W, H), Image.LANCZOS).convert('RGBA')
    s = SS
    shade = Image.new('L', (W, H), 0)
    ImageDraw.Draw(shade).rectangle([220, 612, 1060, 690], fill=120)
    over(im, (24, 2, 30, 255), shade.filter(ImageFilter.GaussianBlur(20)))
    y0 = 600  # bagian bawah digambar besar lalu diperkecil
    low = Image.new('RGBA', (W * s, (H - y0) * s), (0, 0, 0, 0))

    def pt(points):
        return [(x * s, (y - y0) * s) for x, y in points]

    # tulisan dan garis di kedua sisinya
    text = italic_text('NOW LOADING...', font(fonts, 'bahnschrift.ttf', 25 * s, 'Bold'), (255, 255, 255, 255), spacing=2 * s)
    box = text.getbbox()
    tx, ty = round((W * s - text.width) / 2), round((627 - y0) * s - (box[1] + box[3]) / 2)
    lines = Image.new('L', low.size, 0)
    d = ImageDraw.Draw(lines)
    gap = text.width / s / 2 + 26
    for a, b in ((276, 640 - gap), (640 + gap, 1004)):
        d.line(pt([(a, 629), (b, 629)]), fill=255, width=2 * s)
    halo = Image.new('L', low.size, 0)
    halo.paste(text.getchannel('A'), (tx, ty))
    over(low, (0, 0, 0, 220), halo.filter(ImageFilter.GaussianBlur(3 * s)))
    over(low, (255, 40, 190, 255), lines.filter(ImageFilter.GaussianBlur(3 * s)))
    over(low, (255, 150, 226, 255), lines)
    low.alpha_composite(text, (tx, ty))

    # bar kosong: angka-angkanya sama dengan sch_splash.cpp (kFill*)
    def hexagon(half, left, right):
        return polygon_mask(low.size, pt([(left, 660), (left + half, 660 - half), (right - half, 660 - half), (right, 660),
                                          (right - half, 660 + half), (left + half, 660 + half)]))
    outer = hexagon(16, 248, 1032)
    over(low, (255, 40, 190, 255), outer.filter(ImageFilter.GaussianBlur(5 * s)))
    over(low, (236, 226, 240, 255), outer)
    over(low, (70, 52, 78, 255), hexagon(14, 251, 1029))
    over(low, (16, 9, 20, 255), hexagon(12, 253.5, 1026.5))
    im.alpha_composite(low.resize((W, H - y0), Image.LANCZOS), (0, y0))
    im.putalpha(255)
    return im


def icon():
    """Bagian atas sampul (tanda air ada di bagian bawah), persegi."""
    im = Image.open(os.path.join(ASSETS, 'cover-art.png')).convert('RGB')
    side = im.width
    return im.crop((0, 0, side, side)).resize((256, 256), Image.LANCZOS)


def menu_font(fonts):
    text = open(os.path.join(GAME, 'native', 'sch_menu_text.inc'), encoding='utf-8').read()
    used = {chr(c) for c in range(0x20, 0x7F)}
    for m in re.finditer(r'"((?:[^"\\\n]|\\.)*)"', text):
        used.update(m.group(1))
    f = font(fonts, 'seguisb.ttf', 15)
    height, baseline = 18, 14
    glyphs, alpha, offset = [], [], 0
    for c in sorted(used):
        advance = max(1, round(f.getlength(c)))
        width = min(63, advance + 1)
        cell = Image.new('L', (width, height), 0)
        ImageDraw.Draw(cell).text((0, baseline), c, font=f, fill=255, anchor='ls')
        data = cell.tobytes()
        glyphs.append(f'    {{0x{ord(c):X}, {offset}, {width}, {advance}}},')
        alpha.append(','.join(map(str, data)) + ',')
        offset += len(data)
    return '\n'.join(['// Dibuat tools/make-art.py dari sch_menu_text.inc: jangan diubah, jangan di-commit.',
                      f'constexpr int kMenuFontHeight = {height};', 'constexpr MenuGlyph kMenuGlyphs[] = {', *glyphs, '};',
                      'constexpr uint8_t kMenuGlyphAlpha[] = {', *alpha, '};', ''])


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--fonts', default='/mnt/c/Windows/Fonts')
    ap.add_argument('--preview', help='tulis juga PNG untuk dilihat')
    a = ap.parse_args()
    version = re.search(r'^version\s*=\s*(\S+)', open(os.path.join(GAME, 'nro.ini'), encoding='utf-8').read(), re.M).group(1)
    shown = version[:-2] if version.endswith('.0') and version.count('.') == 2 else version

    entries = [('bg', background(shown, a.fonts))]
    for lang, labels in LABELS.items():
        for i, label in enumerate(labels):
            for on in (0, 1):
                entries.append((f'b{i}{lang}{on}', button(label, bool(on), a.fonts)))
    for lang, words in POPUP.items():
        entries.append((f'pop{lang}', popup(*words, a.fonts)))
    for i, label in enumerate(GAMES):
        for on in (0, 1):
            entries.append((f'g{i}{on}', game_bar(label, bool(on), a.fonts)))
    # "SCA1", jumlah, lalu tiap entri: nama[12], lebar, tinggi, offset, ukuran
    head, blob, at = [], [], 8 + 28 * len(entries)
    for name, im in entries:
        data = im.tobytes()
        head.append(struct.pack('<12sIIII', name.encode(), im.width, im.height, at, len(data)))
        blob.append(data)
        at += len(data)
    with open(os.path.join(GAME, 'native', 'sch_menu_art.bin'), 'wb') as out:
        out.write(b'SCA1' + struct.pack('<I', len(entries)) + b''.join(head) + b''.join(blob))
    picture = splash(a.fonts)
    with open(os.path.join(GAME, 'splash.rgba'), 'wb') as out:
        out.write(picture.tobytes())
    small = icon()
    small.save(os.path.join(GAME, 'icon.jpg'), quality=92, progressive=False, subsampling=0)
    with open(os.path.join(GAME, 'native', 'sch_menu_font.inc'), 'w', encoding='utf-8', newline='\n') as out:
        out.write(menu_font(a.fonts))
    print(f'make-art: {len(entries)} gambar menu, splash, ikon, font (v{shown})')

    if a.preview:
        os.makedirs(a.preview, exist_ok=True)
        art = dict(entries)
        for lang, chosen in (('en', 0), ('id', 1)):
            screen = art['bg'].copy()
            for i, centre in enumerate((421, 486, 546, 606)):
                bar = art[f'b{i}{lang}{int(i == chosen)}']
                screen.alpha_composite(bar, (0, centre - bar.height // 2))
            screen.convert('RGB').save(os.path.join(a.preview, f'menu-{lang}.png'))
            screen.alpha_composite(art[f'pop{lang}'], (POPUP_X - MARGIN, POPUP_Y - MARGIN))
            for i, centre in enumerate(GAME_CENTRE):
                bar = art[f'g{i}{int(i == chosen)}']
                screen.alpha_composite(bar, (POPUP_X + GAME_X - MARGIN, POPUP_Y + centre - bar.height // 2))
            screen.convert('RGB').save(os.path.join(a.preview, f'popup-{lang}.png'))
        picture.convert('RGB').save(os.path.join(a.preview, 'splash.png'))
        small.save(os.path.join(a.preview, 'icon.png'))


if __name__ == '__main__':
    sys.exit(main())
