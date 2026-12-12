# SPDX-License-Identifier: GPL-3.0-or-later
"""build/shots/*.ppm -> screenshots/*.png (2 kat büyütülmüş)."""
from pathlib import Path
from PIL import Image

Path("screenshots").mkdir(exist_ok=True)
for p in sorted(Path("build/shots").glob("*.ppm")):
    im = Image.open(p)
    im.resize((im.width * 2, im.height * 2), Image.NEAREST).save(f"screenshots/{p.stem}.png", optimize=True)
