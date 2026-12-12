"""DMT-99 arayüz taslakları (320x240, RGB565). Çalıştır: python3 mockups/render.py"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

OUT = Path(__file__).parent
W, H = 320, 240
WALCF = str(OUT.parent / "assets/walcf-%s.ttf")


def F(size, weight="Regular"):
    return ImageFont.truetype(WALCF % ("Medium" if weight == "Regular" else weight), size)


# bg zemin, pan panel, fg ana yazı, dim ikincil yazı, acc vurgu, line çizgi, warn uyarı
THEMES = {
    "Lacivert": dict(bg="#000c28", pan="#001c48", fg="#f8fcf8", dim="#98b0d8", acc="#58c8f8", line="#183060", warn="#ff5a4f"),
    "Kağıt": dict(bg="#f8f8f0", pan="#e0e0d8", fg="#15181a", dim="#5d646a", acc="#0b5f8a", line="#c0c0b8", warn="#c62318"),
    "Turuncu": dict(bg="#000000", pan="#201408", fg="#ff7a00", dim="#b86820", acc="#ffc080", line="#402810", warn="#ff4040"),
    "Yeşil": dict(bg="#000000", pan="#082010", fg="#38e878", dim="#28a058", acc="#b0f8c8", line="#104020", warn="#ff5a4f"),
}


class Screen:
    def __init__(self, theme):
        self.t = THEMES[theme]
        self.im = Image.new("RGB", (W, H), self.t["bg"])
        self.d = ImageDraw.Draw(self.im)

    def text(self, xy, s, size, col="fg", weight="Regular", anchor="ls"):
        self.d.text(xy, s, font=F(size, weight), fill=self.t[col], anchor=anchor)

    def digits(self, right, base, s, size, col="fg", weight="Medium"):
        """Eşit genişlikte rakam: değer değişince yazı titremez."""
        f = F(size, weight)
        cell = max(f.getlength(c) for c in "0123456789")
        x = right
        for c in reversed(s):
            w = cell if c.isdigit() else f.getlength(c)
            x -= w
            self.d.text((x + w / 2, base), c, font=f, fill=self.t[col], anchor="ms")
        return x

    def rect(self, box, col):
        self.d.rectangle(box, fill=self.t[col])

    def hline(self, y, x0=0, x1=W):
        self.d.line((x0, y, x1, y), fill=self.t["line"])

    def battery(self, x, y, pct=82):
        self.d.rectangle((x, y, x + 20, y + 10), outline=self.t["dim"])
        self.rect((x + 21, y + 3, x + 22, y + 7), "dim")
        self.rect((x + 2, y + 2, x + 2 + 16 * pct // 100, y + 8), "dim")


V = dict(mode="DC Gerilim", short="V DC", val="12.35", unit="V", auto="Otomatik", min="12.30", max="12.40", avg="12.34", labels=("Min", "Ort", "Maks"))
EN = dict(V, mode="DC Voltage", auto="Auto", labels=("Min", "Avg", "Max"))


# --- 4 yerleşim ---
def a_sade(s, r=V):
    s.text((14, 25), r["mode"], 16, weight="Medium")
    s.text((272, 25), r["auto"], 13, "dim", anchor="rs")
    s.battery(284, 14)
    s.digits(266, 142, r["val"], 78)
    s.text((274, 142), r["unit"], 32, "acc", "Medium")
    s.hline(184, 14, 306)
    for x, k, v in zip((14, 118, 222), r.get("labels", V["labels"]), (r["min"], r["avg"], r["max"])):
        s.text((x, 204), k, 13, "dim")
        s.text((x, 226), v, 18, weight="Medium")


def b_endustri(s, r=V):
    s.rect((0, 0, 75, H), "pan")
    modes = ("V DC", "V AC", "Ω", "Diyot", "Kap.", "Hz")
    for i, m in enumerate(modes):
        y = i * 40
        if m == r["short"]:
            s.rect((0, y, 75, y + 39), "acc")
            s.text((14, y + 26), m, 16, "bg", "Bold")
        else:
            s.text((14, y + 26), m, 16, "dim")
    s.text((90, 25), r["auto"], 13, "dim")
    s.battery(284, 14)
    s.digits(306, 128, r["val"], 72, weight="Bold")
    s.text((306, 164), r["unit"], 26, "acc", "Medium", "rs")
    s.hline(188, 90, 306)
    s.text((90, 207), "Min", 13, "dim")
    s.text((90, 228), r["min"], 17, weight="Medium")
    s.text((306, 207), "Maks", 13, "dim", anchor="rs")
    s.text((306, 228), r["max"], 17, weight="Medium", anchor="rs")


def c_lab(s, r=V):
    s.rect((0, 0, W, 29), "pan")
    s.text((12, 21), r["mode"], 15, weight="Bold")
    s.text((272, 21), r["auto"], 13, "dim", anchor="rs")
    s.battery(284, 10)
    s.digits(266, 102, r["val"], 66)
    s.text((274, 102), r["unit"], 28, "acc", "Medium")
    s.hline(122)
    pts = [31, 29, 30, 26, 24, 27, 22, 20, 23, 18, 20, 15, 17, 19, 14, 12, 15, 17, 13, 16, 18, 15, 19, 17, 21, 18, 16, 19]
    s.text((12, 141), "Son 60 s", 12, "dim")
    for y in (150, 176, 202):
        s.hline(y, 12, 222)
    s.d.line([(12 + i * 210 / 27, 140 + p * 1.8) for i, p in enumerate(pts)], fill=s.t["acc"], width=2)
    for y, k, v in ((141, "Maks", r["max"]), (176, "Ort", r["avg"]), (211, "Min", r["min"])):
        s.text((236, y), k, 12, "dim")
        s.text((236, y + 18), v, 16, weight="Medium")


def d_buyuk(s, r=V):
    s.battery(284, 14)
    s.text((14, 26), r["short"], 18, "acc", "Bold")
    s.digits(308, 158, r["val"], 100, weight="Bold")
    s.text((308, 218), r["unit"], 36, weight="Medium", anchor="rs")
    s.text((14, 218), r["auto"], 15, "dim")


# --- Diğer ekranlar (A yerleşimiyle) ---
def diode_short(s):
    a_sade(s, dict(mode="Diyot", auto="", val="0.002", unit="V", min="0.001", max="0.612", avg="0.094"))
    s.rect((0, 184, W, H), "warn")
    s.text((160, 219), "KISA DEVRE", 22, "bg", "Bold", "ms")


def menu(s):
    s.text((14, 28), "Ayarlar", 18, weight="Bold")
    rows = (("Dil", "Türkçe"), ("Tema", "Lacivert"), ("Parlaklık", "%70"), ("Otomatik kapanma", "15 dk"), ("Açılış modu", "Son kullanılan"), ("Bip sesi", "Açık"))
    for i, (k, v) in enumerate(rows):
        y = 41 + i * 33
        if i == 1:
            s.rect((0, y, W, y + 32), "pan")
            s.rect((0, y, 3, y + 32), "acc")
        s.text((14, y + 22), k, 16)
        s.text((306, y + 22), v, 16, "acc" if i == 1 else "dim", anchor="rs")


def charging(s):
    s.text((160, 58), "Şarj oluyor", 22, weight="Bold", anchor="ms")
    s.text((160, 124), "%82", 54, weight="Medium", anchor="ms")
    s.rect((60, 144, 260, 149), "pan")
    s.rect((60, 144, 224, 149), "acc")
    s.text((160, 190), "Ölçüm kapalı", 17, "warn", "Bold", "ms")
    s.text((160, 214), "Probları devreden ayırın", 15, "dim", anchor="ms")


def shot(fn, theme):
    s = Screen(theme)
    fn(s)
    s.im = s.im.point([v & 0xF8 for v in range(256)] + [v & 0xFC for v in range(256)] + [v & 0xF8 for v in range(256)])
    return s.im


def sheet(name, items):
    """2 sütun, 2x büyütme."""
    pad, cap = 28, 44
    rows = (len(items) + 1) // 2
    im = Image.new("RGB", (2 * 640 + 3 * pad, rows * (480 + cap + pad) + pad), "#777b80")
    d = ImageDraw.Draw(im)
    for i, (title, shot_) in enumerate(items):
        x, y = pad + i % 2 * (640 + pad), pad + i // 2 * (480 + cap + pad)
        d.text((x, y + 30), title, font=F(26, "Bold"), fill="white", anchor="ls")
        im.paste(shot_.resize((640, 480), Image.NEAREST), (x, y + cap))
    im.save(OUT / name)


sheet("1-yerlesimler.png", [("A  Sade", shot(a_sade, "Lacivert")), ("B  Mod listeli", shot(b_endustri, "Lacivert")),
                            ("C  Laboratuvar", shot(c_lab, "Lacivert")), ("D  Dev rakam", shot(d_buyuk, "Lacivert"))])
sheet("2-temalar.png", [(n, shot(a_sade, n)) for n in THEMES])
sheet("2-themes.png", [(en, shot(lambda s: a_sade(s, EN), tr)) for tr, en in zip(THEMES, ("Navy", "Paper", "Orange", "Green"))])
sheet("3-ekranlar.png", [("Diyotta kısa devre", shot(diode_short, "Lacivert")), ("Ayarlar", shot(menu, "Lacivert")),
                         ("Şarj ekranı", shot(charging, "Lacivert")), ("C yerleşimi, Kağıt tema", shot(c_lab, "Kağıt"))])
