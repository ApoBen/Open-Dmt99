# SPDX-License-Identifier: GPL-3.0-or-later
"""Yarı kurt yarı geyik logo. Çalıştır: python3 tools/logo.py -> assets/logo.png, ui/logo_data.c

ui/logo_data.c üç 'harfli' bir fonttur: A zemin gölgesi, B kurt, C geyik; gfx_text ile üst üste çizilir.
"""
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter
from rle import rle

ROOT = Path(__file__).resolve().parent.parent
S, OX, OY = 8, 10, 14  # üst örnekleme ve çizim kaydırması; koordinatlar 220x210 ızgarada

WOLF = [[(98, 78), (80, 66), (36, 14), (30, 74), (8, 116), (28, 114), (16, 142), (40, 138), (38, 160), (60, 154), (76, 186), (98, 198)]]
WOLF_CUT = [[(43, 38), (41, 74), (66, 66)],                            # kulak içi
            [(46, 104), (82, 116), (80, 127), (62, 122)],              # göz
            [(80, 172), (98, 172), (98, 187), (89, 185)],              # burun
            [(98, 92), (94, 98), (90, 132), (84, 158), (88, 160), (98, 130)]]  # burun kemiği
DEER = [[(102, 78), (116, 68), (134, 84), (136, 108), (128, 144), (122, 180), (112, 194), (102, 198)],
        [(138, 88), (158, 74), (190, 70), (176, 94), (154, 106), (139, 104)]]
DEER_CUT = [[(148, 92), (160, 83), (176, 79), (167, 90), (152, 98)], [(112, 112), (129, 104), (129, 116), (119, 121)],
            [(102, 172), (118, 172), (113, 183), (102, 187)], [(102, 130), (112, 160), (116, 158), (109, 130), (106, 98), (102, 92)]]
ANTLER = [[(120, 76), (126, 48), (146, 28), (154, -8)], [(125, 52), (112, 32), (112, 6)], [(138, 36), (170, 26), (184, 2)], [(163, 28), (192, 34)]]


def half(polys, cuts, strokes=()):
    im = Image.new("L", (220 * S, 215 * S))
    d = ImageDraw.Draw(im)

    def at(p):
        return [((x + OX) * S, (y + OY) * S) for x, y in p]
    for p in polys:
        d.polygon(at(p), fill=255)
    for p in strokes:
        q = at(p)
        d.line(q, fill=255, width=9 * S)
        for x, y in q[1:-1]:
            r = 4.2 * S
            d.ellipse((x - r, y - r, x + r, y + r), fill=255)
    for p in cuts:
        d.polygon(at(p), fill=0)
    return im


def make(height):
    """(gölge, kurt, geyik) kapsama resimleri, istenen yükseklikte."""
    wolf, deer = half(WOLF, WOLF_CUT), half(DEER, DEER_CUT, ANTLER)
    solid = ImageChops.lighter(half(WOLF, []), half(DEER, [], ANTLER))
    ImageDraw.Draw(solid).rectangle(((97 + OX) * S, (78 + OY) * S, (103 + OX) * S, (197 + OY) * S), fill=255)
    # boynuzla kulak arasında kopuk dalga parçası kalmasın
    ImageDraw.Draw(solid).polygon([((x + OX) * S, (y + OY) * S) for x, y in ((122, 76), (138, 36), (192, 34), (190, 70), (138, 90))], fill=255)
    size = (round(220 * height / 215), height)
    small = [i.resize(size, Image.LANCZOS) for i in (solid, wolf, deer)]
    small[0] = small[0].filter(ImageFilter.MaxFilter(7))  # dalga kafaya değmesin
    return small


def write_c(height):
    px, glyphs = [], []
    for ch, im in zip("ABC", make(height)):
        q = im.point([(v * 15 + 127) // 255 for v in range(256)])
        l, t, r, b = q.getbbox()
        glyphs.append(f"{{'{ch}', {len(px)}, {r - l}, {b - t}, {l}, {height - t - 10}, 0}}")
        px += rle([q.getpixel((x, y)) for y in range(t, b) for x in range(l, r)])
    lines = "\n".join("    " + ", ".join(map(str, px[i:i + 24])) + "," for i in range(0, len(px), 24))
    (ROOT / "ui/logo_data.c").write_text(
        "// SPDX-License-Identifier: GPL-3.0-or-later\n// tools/logo.py üretir, elle değiştirme.\n#include \"logo.h\"\n"
        f"static const uint8_t px[] = {{\n{lines}\n}};\nstatic const glyph_t g[] = {{{', '.join(glyphs)}}};\nconst font_t logo = {{g, 3, px}};\n")
    print("logo:", len(px), "bayt")


def android_icon(height):
    """Uyarlanabilir simgenin ön katmanı: 432x432 (108dp, xxxhdpi), logo 66dp güvenli alanın içinde."""
    _, w, d = make(height)
    im = Image.new("RGBA", (432, 432))
    pos = ((432 - w.width) // 2, (432 - height) // 2 + 8)
    im.paste("#58c8f8", pos, w)
    im.paste("#f8fcf8", pos, d)
    out = ROOT / "android/app/src/main/res/drawable-nodpi/ic_launcher_foreground.png"
    out.parent.mkdir(parents=True, exist_ok=True)
    im.save(out, optimize=True)


if __name__ == "__main__":
    write_c(136)
    _, w, d = make(860)
    im = Image.new("RGB", w.size, "#000c28")
    im.paste("#58c8f8", mask=w)
    im.paste("#f8fcf8", mask=d)
    im.save(ROOT / "assets/logo.png")
    android_icon(220)

