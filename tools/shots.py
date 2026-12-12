# SPDX-License-Identifier: GPL-3.0-or-later
"""build/shots/*.ppm -> screenshots/*.png (2 kat büyütülmüş)."""
from pathlib import Path
from PIL import Image

Path("screenshots").mkdir(exist_ok=True)
for p in sorted(Path("build/shots").glob("*.ppm")):
    im = Image.open(p)
    im.resize((im.width * 2, im.height * 2), Image.NEAREST).save(f"screenshots/{p.stem}.png", optimize=True)

# README için toplu görüntü: aynı dilde altı ekran, farklı temalar
PICK = ("lacivert-walcf-1-ana", "kagit-walcf-2-grafik", "turuncu-daecer-1-ana", "lacivert-walcf-3-ayar", "yesil-walcf-5-canli", "lacivert-daecer-6-sarj")
for lang in ("tr", "en"):
    sheet = Image.new("RGB", (3 * 330 + 10, 2 * 250 + 10), "#777b80")
    for k, n in enumerate(PICK):
        sheet.paste(Image.open(f"build/shots/{lang}-{n}.ppm"), (10 + k % 3 * 330, 10 + k // 3 * 250))
    sheet.save(f"docs/img/ekranlar-{lang}.png", optimize=True)
