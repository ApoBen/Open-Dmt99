# SPDX-License-Identifier: GPL-3.0-or-later
"""ui/font_data.c'yi assets/*.ttf dosyalarından üretir: python3 tools/mkfont.py"""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont
from rle import rle

ROOT = Path(__file__).resolve().parent.parent
TEXT = "".join(map(chr, range(32, 127))) + "çğıöşüÇĞİÖŞÜΩµ°"
UNITS = "VAFHzCmkMnsµΩ%°"
DIGITS = "0123456789.-OL %"
LOGO = DIGITS + "DMT" + "\U00010C45\U00010C07\U00010C3C\U00010C1C"
FAMILIES = ("walcf", "daecer")


def big_size():
    """"big" rakam yazısı: iki ailede de "8.888" 312 pikselden dar, önüne xl "-" konunca 318 pikselden dar kalan en büyük boyut."""
    def adv(font, s):
        return sum(round(font.getlength(c)) for c in s)  # gfx_text_w ile aynı: glif başına yuvarlanmış genişlik
    def fam(f, n, style="Medium"):
        return ImageFont.truetype(str(ROOT / f"assets/{f}-{style}.ttf"), n, layout_engine=ImageFont.Layout.BASIC)
    fits = [n for n in range(40, 200)
            if all(adv(fam(f, n), "8.888") <= 312 and adv(fam(f, 66), "-") + adv(fam(f, n), "8.888") <= 318
                   for f in FAMILIES)]
    assert fits and fits[-1] < 199, "big boyutu aralığın dışında"
    return max(fits)


FONTS = [("s", 13, "Medium", TEXT), ("m", 16, "Medium", TEXT), ("l", 22, "Bold", TEXT),
         ("u", 30, "Medium", UNITS), ("xl", 66, "Medium", LOGO), ("xxl", 78, "Medium", DIGITS),
         ("big", big_size(), "Medium", DIGITS)]


def render(font, ch):
    """ch'yi (64,128)'e 'ls' çizer; sıfırdan farklı 4 bit piksellerin sıkı kutusunu kırpıp rle ile sıkıştırır."""
    img = Image.new("L", (256, 256))
    ImageDraw.Draw(img).text((64, 128), ch, anchor="ls", font=font, fill=255)
    if ch == " ":
        return 0, 0, 0, 0, b""
    px = img.load()
    nz = [(px[x, y], x, y) for y in range(256) for x in range(256) if (px[x, y] * 15 + 127) // 255]
    l, r = min(x for _, x, _ in nz), max(x for _, x, _ in nz)
    t, b = min(y for _, _, y in nz), max(y for _, _, y in nz)
    a = [(px[x, y] * 15 + 127) // 255 for y in range(t, b + 1) for x in range(l, r + 1)]
    return l - 64, 128 - t, r - l + 1, b - t + 1, rle(a)


def rows(items, n):
    return "\n".join("    " + ", ".join(items[i:i + n]) + "," for i in range(0, len(items), n))


out = ["// SPDX-License-Identifier: GPL-3.0-or-later", "// tools/mkfont.py üretir, elle değiştirme.", '#include "fonts.h"']
sets, total = [], 0
for family in FAMILIES:
    members = []
    for key, size, style, chars in FONTS:
        font = ImageFont.truetype(str(ROOT / f"assets/{family}-{style}.ttf"), size, layout_engine=ImageFont.Layout.BASIC)
        digits = {round(font.getlength(c)) for c in "0123456789" if c in chars}
        assert len(digits) <= 1, f"{family} {key}: rakam genişlikleri eşit değil"
        px, glyphs = b"", []
        for ch in sorted(set(chars)):
            x, y, w, h, data = render(font, ch)
            glyphs.append(f"{{{ord(ch)}, {len(px)}, {w}, {h}, {x}, {y}, {round(font.getlength(ch))}}}")
            px += data
        name = f"{family}_{key}"
        out += [f"static const uint8_t {name}_px[] = {{\n{rows([str(v) for v in px], 24)}\n}};",
                f"static const glyph_t {name}_g[] = {{\n{rows(glyphs, 3)}\n}};"]
        members.append(f".{key} = {{{name}_g, {len(glyphs)}, {name}_px}}")
        total += len(px)
    sets.append(f"    [FONT_{family.upper()}] = {{{', '.join(members)}}},")
out += ["const fontset_t fontsets[FONT_N] = {", *sets, "};"]
(ROOT / "ui/font_data.c").write_text("\n".join(out) + "\n")
print(f"toplam piksel: {total} bayt")
