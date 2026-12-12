# SPDX-License-Identifier: GPL-3.0-or-later
"""walcf (yuvarlak) ve daecer (Orhun esinli, köşeli): DMT-99 için sıfırdan çizilmiş yazı tipleri.
Çalıştır: python3 tools/fonts.py  -> assets/*.ttf

Her harf, kalınlığı olan çizgilerden (stroke) kurulur; koordinatlar 1000 birimlik em karesinde.
"""
from math import atan2, cos, degrees, hypot, radians, sin
from pathlib import Path

from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

CAP, XH, DESC, SB = 700, 510, -200, 54
OUT = Path(__file__).resolve().parent.parent / "assets"


def offset(pts, h, closed):
    """Çizgiyi h yarı kalınlığında çokgene çevirir; köşeler gönyeli (miter)."""
    pts = [p for i, p in enumerate(pts) if i == 0 or hypot(p[0] - pts[i - 1][0], p[1] - pts[i - 1][1]) > 0.5]
    if closed and hypot(pts[0][0] - pts[-1][0], pts[0][1] - pts[-1][1]) < 0.5:
        pts.pop()
    n = len(pts)

    def normal(a, b):
        d = hypot(b[0] - a[0], b[1] - a[1])
        return (a[1] - b[1]) / d, (b[0] - a[0]) / d

    left, right = [], []
    for i, p in enumerate(pts):
        ns = []
        if closed or i > 0:
            ns.append(normal(pts[i - 1], p))
        if closed or i < n - 1:
            ns.append(normal(p, pts[(i + 1) % n]))
        mx, my = sum(v[0] for v in ns) / len(ns), sum(v[1] for v in ns) / len(ns)
        k = h / max(mx * mx + my * my, 0.18)
        left.append((p[0] + mx * k, p[1] + my * k))
        right.append((p[0] - mx * k, p[1] - my * k))
    return (left, right[::-1]) if closed else (left + right[::-1],)


def area(c):
    return sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(c, c[1:] + c[:1])) / 2


class G:
    """Harf çizimi. x,y verilen kutular dış kenardır; çizgi ortası içeri h kadar kaydırılır."""

    rune, peak, cut = False, True, 150  # rune: daecer; sivri tepeler ve köşe kesimi

    def __init__(self, w, peak=None):
        self.w, self.h, self.out = w, w / 2, []
        if peak is not None:
            self.peak, self.cut = peak, 105

    def E(self, l, b, r, t, a0, a1, n=None):
        """walcf'de yumuşak yay, daecer'de taşa kazınmış gibi köşeli çokgen. n: zorunlu yay üssü."""
        h = self.h
        cx, cy, rx, ry = (l + r) / 2, (b + t) / 2, (r - l) / 2 - h, (t - b) / 2 - h
        if n or not self.rune:
            e, steps, pts = 2 / (n or 2.55), max(8, int(abs(a1 - a0) / 6)), []
            for i in range(steps + 1):
                a = radians(a0 + (a1 - a0) * i / steps)
                c, s = cos(a), sin(a)
                pts.append((cx + rx * abs(c) ** e * (1 if c >= 0 else -1), cy + ry * abs(s) ** e * (1 if s >= 0 else -1)))
            return pts
        ch = 1.0 if self.peak else min(1.0, self.cut / rx)      # peak: tepe ve dip sivri
        cv = min(0.92, (self.cut * (1.15 if self.peak else 1)) / ry)
        quad = [(1, 1 - cv), (1 - ch, 1)]
        vs = quad + [(-x, y) for x, y in quad[::-1]] + [(-x, -y) for x, y in quad] + [(x, -y) for x, y in quad[::-1]]
        vs = [v for i, v in enumerate(vs) if v != vs[i - 1]]
        ang = [degrees(atan2(y, x)) % 360 for x, y in vs]

        def at(deg):
            c, s_ = cos(radians(deg)), sin(radians(deg))
            for (x0, y0), (x1, y1) in zip(vs, vs[1:] + vs[:1]):
                d = c * (y1 - y0) - s_ * (x1 - x0)
                if abs(d) > 1e-9:
                    u, k = (s_ * x0 - c * y0) / d, (x0 * (y1 - y0) - y0 * (x1 - x0)) / d
                    if k > 0 and -1e-6 <= u <= 1 + 1e-6:
                        return c * k, s_ * k
        lo, hi = min(a0, a1), max(a0, a1)
        mids = sorted((v + 360 * k, i) for i, v in enumerate(ang) for k in (-2, -1, 0, 1, 2) if lo + 1 < v + 360 * k < hi - 1)
        pts = [at(lo), *(vs[i] for _, i in mids), at(hi)]
        if a1 < a0:
            pts.reverse()
        return [(cx + rx * x, cy + ry * y) for x, y in pts]

    def add(self, *pts):
        c = offset(list(pts), self.h, False)[0]
        self.out.append(c if area(c) < 0 else c[::-1])

    def ring(self, pts):
        a, b = offset(pts, self.h, True)
        big, small = (a, b) if abs(area(a)) > abs(area(b)) else (b, a)
        self.out.append(big if area(big) < 0 else big[::-1])
        self.out.append(small if area(small) > 0 else small[::-1])

    def O(self, l, b, r, t):
        self.ring(self.E(l, b, r, t, 0, 360))

    def leg(self, *pts):
        """add gibi, ama taban çizgisinde yatay kesilir."""
        self.add(*pts)
        c, r = self.out.pop(), []
        for a, b in zip(c, c[1:] + c[:1]):
            if a[1] >= 0:
                r.append(a)
            if (a[1] >= 0) != (b[1] >= 0):
                r.append((a[0] + (b[0] - a[0]) * a[1] / (a[1] - b[1]), 0))
        self.out.append(r)

    def V(self, x, y0, y1):
        self.add((x, y0), (x, y1))

    def H(self, y, x0, x1):
        self.add((x0, y), (x1, y))

    def D(self, x0, y0, x1, y1):
        """Uçları yatay kesilmiş eğik çizgi."""
        k = self.h * hypot(x1 - x0, y1 - y0) / abs(y1 - y0)
        c = [(x0 - k, y0), (x1 - k, y1), (x1 + k, y1), (x0 + k, y0)]
        self.out.append(c if area(c) < 0 else c[::-1])

    def dot(self, x, y):
        s = self.w * 0.6
        self.out.append([(x - s, y), (x - s, y + 2 * s), (x + s, y + 2 * s), (x + s, y)])


def glyphs(w):
    h, q = w / 2, w * 0.6  # q: nokta yarı genişliği
    k = h * 1.12           # eğik çizgilerin yaklaşık yatay yarı genişliği
    T, X = CAP, XH
    res = {}

    def g(ch, width):
        def deco(fn):
            c = G(w, False if ch in "0123456789%°" else None)  # rakamlar okunaklı kalsın diye sivrilmez
            fn(c)
            res[ch] = (width, c.out)
            return fn
        return deco

    def arch(c, l, r, t, foot=0):
        c.add(*c.E(l, t - 400, r, t, 180, 0), (r - h, foot))

    # --- rakamlar: hepsi 440 geniş, böylece değer değişince yazı oynamaz ---
    N, M = 440, 375
    g("0", N)(lambda c: c.O(0, 0, N, T))
    g("1", N)(lambda c: (c.V(250, 0, T), c.D(95, 545, 250 + h - k, T)))
    g("2", N)(lambda c: (c.add(*c.E(5, T - 410, N - 8, T, 165, -28), (h + 12, h), (N, h))))
    g("3", N)(lambda c: (c.add(*c.E(12, M - h, N - 14, T, 155, -90), (170, M)), c.add((170, M), *c.E(0, 0, N, M + h, 90, -155))))
    g("4", N)(lambda c: (c.D(k, 150, 250, T), c.H(150 + h, k - h, N), c.V(325, 0, 400)))
    g("5", N)(lambda c: (c.add((N - 25, T - h), (h + 30, T - h), (h + 12, 385), *c.E(0, 0, N, 445, 128, -155))))
    g("6", N)(lambda c: (c.O(0, 0, N, 440), c.add((318, T - 22), (205, 525), (100, 370), (h, 215))))
    g("7", N)(lambda c: c.leg((8, T - h), (N - h, T - h), (N - h, T - 130), (140, -60)))
    g("8", N)(lambda c: (c.O(18, M - h, N - 18, T), c.O(0, 0, N, M + h)))
    g("9", N)(lambda c: (c.O(0, T - 440, N, T), c.add((N - 318, 22), (N - 205, 175), (N - 100, 330), (N - h, T - 215))))

    # --- büyük harfler ---
    g("A", 560)(lambda c: (c.D(k, 0, 280, T), c.D(560 - k, 0, 280, T), c.H(195, 110, 450)))

    @g("B", 500)
    def _(c):
        c.V(h, 0, T)
        c.add((h, T - h), *c.E(90, M - h, 480, T, 90, -90), (h, M))
        c.add((h, M), *c.E(70, 0, 500, M + h, 90, -90), (h, h))

    def C(c):
        c.add(*c.E(0, 0, 520, T, 42, 318))
    g("C", 505)(C)
    g("D", 540)(lambda c: c.ring([(h, h), *c.E(20, 0, 540, T, -90, 90), (h, T - h)]))
    g("E", 450)(lambda c: (c.V(h, 0, T), c.H(T - h, 0, 450), c.H(M - 15, 0, 410), c.H(h, 0, 450)))
    g("F", 440)(lambda c: (c.V(h, 0, T), c.H(T - h, 0, 440), c.H(M - 25, 0, 400)))

    def Gg(c):
        c.add(*c.E(0, 0, 530, T, 42, 360), (290, T / 2))
    g("G", 530)(Gg)
    g("H", 530)(lambda c: (c.V(h, 0, T), c.V(530 - h, 0, T), c.H(M - 15, 0, 530)))
    g("I", w)(lambda c: c.V(h, 0, T))
    g("J", 400)(lambda c: c.add((400 - h, T), *c.E(0, 0, 400, 400, 0, -155)))
    g("K", 520)(lambda c: (c.V(h, 0, T), c.D(h + 30, 235, 505 - k, T), c.D(520 - k, 0, 225, 415)))
    g("L", 430)(lambda c: (c.V(h, 0, T), c.H(h, 0, 430)))
    g("M", 640)(lambda c: (c.V(h, 0, T), c.V(640 - h, 0, T), c.D(320, 170, k, T), c.D(320, 170, 640 - k, T)))
    g("N", 540)(lambda c: (c.V(h, 0, T), c.V(540 - h, 0, T), c.D(540 - k, 0, k, T)))
    g("O", 550)(lambda c: c.O(0, 0, 550, T))

    def P(c):
        c.V(h, 0, T)
        c.add((h, T - h), *c.E(70, 285, 490, T, 90, -90), (h, 285 + h))
    g("P", 490)(P)
    g("Q", 550)(lambda c: (c.O(0, 0, 550, T), c.D(545 - k, -40, 330, 200)))
    g("R", 510)(lambda c: (P(c), c.D(510 - k, 0, 275, 330)))

    def S(W, t):
        m = t * 0.52
        return lambda c: c.add(*c.E(10, m - h, W - 10, t, 35, 270), *c.E(0, 0, W, m + h, 90, -148))
    g("S", 480)(S(480, T))
    g("T", 500)(lambda c: (c.V(250, 0, T), c.H(T - h, 0, 500)))

    def U(c):
        c.add((h, T), *c.E(0, 0, 530, 440, 180, 360), (530 - h, T))
    g("U", 530)(U)
    g("V", 540)(lambda c: (c.D(270, 0, k, T), c.D(270, 0, 540 - k, T)))
    g("W", 800)(lambda c: (c.D(215, 0, k, T), c.D(215, 0, 400, T), c.D(585, 0, 400, T), c.D(585, 0, 800 - k, T)))
    g("X", 530)(lambda c: (c.D(k, 0, 520 - k, T), c.D(530 - k, 0, 10 + k, T)))
    g("Y", 530)(lambda c: (c.V(265, 0, 330), c.D(265, 290, k, T), c.D(265, 290, 530 - k, T)))
    g("Z", 480)(lambda c: (c.H(T - h, 10, 470), c.H(h, 0, 480), c.D(k, h, 470 - k, T - h)))

    # --- küçük harfler ---
    @g("a", 440)
    def _(c):
        c.add(*c.E(12, X - 380, 440, X, 152, 0), (440 - h, 0))
        c.add((440 - h, 300 - h), (230, 300 - h), *c.E(0, 0, 400, 300, 90, 285), (440 - h, 105))
    g("b", 465)(lambda c: (c.V(h, 0, T + 20), c.O(0, 0, 465, X)))
    g("c", 415)(lambda c: c.add(*c.E(0, 0, 430, X, 42, 318)))
    g("d", 465)(lambda c: (c.V(465 - h, 0, T + 20), c.O(0, 0, 465, X)))
    g("e", 455)(lambda c: c.add((h, X / 2), *c.E(0, 0, 455, X, 0, 318)))
    g("f", 300)(lambda c: (c.add((105, 0), *c.E(105 - h, 350, 420, T + 20, 180, 92)), c.H(X - h, 0, 290)))

    def gg(c):
        c.O(0, 0, 465, X)
        c.add((465 - h, X), *c.E(10, DESC, 465, 190, 0, -148))
    g("g", 465)(gg)
    g("h", 450)(lambda c: (c.V(h, 0, T + 20), arch(c, 0, 450, X)))
    g("ı", w)(lambda c: c.V(h, 0, X))
    g("i", w)(lambda c: (c.V(h, 0, X), c.dot(h, 610)))
    g("j", w + 40)(lambda c: (c.add((40 + h, X), *c.E(-230, DESC, 40 + w, 130, 0, -85)), c.dot(40 + h, 610)))
    g("k", 440)(lambda c: (c.V(h, 0, T + 20), c.D(h + 25, 165, 425 - k, X), c.D(440 - k, 0, 195, 305)))
    g("l", 190)(lambda c: c.add((h, T + 20), *c.E(0, 0, 330, 330, 180, 262)))

    def m(c):
        c.V(h, 0, X)
        arch(c, 0, 385, X)
        arch(c, 385 - w, 770 - w, X)
    g("m", 770 - w)(m)
    g("n", 450)(lambda c: (c.V(h, 0, X), arch(c, 0, 450, X)))
    g("o", 465)(lambda c: c.O(0, 0, 465, X))
    g("p", 465)(lambda c: (c.V(h, DESC, X), c.O(0, 0, 465, X)))
    g("q", 465)(lambda c: (c.V(465 - h, DESC, X), c.O(0, 0, 465, X)))
    g("r", 275)(lambda c: (c.V(h, 0, X), c.add(*c.E(0, X - 400, 440, X, 180, 78))))
    g("s", 400)(S(400, X))
    g("t", 310)(lambda c: (c.add((105, 650), *c.E(105 - h, 0, 420, 340, 180, 268)), c.H(X - h, 0, 300)))

    def u(c):
        c.add((h, X), *c.E(0, 0, 450, 400, 180, 360))
        c.V(450 - h, 0, X)
    g("u", 450)(u)
    g("v", 450)(lambda c: (c.D(225, 0, k, X), c.D(225, 0, 450 - k, X)))
    g("w", 680)(lambda c: (c.D(185, 0, k, X), c.D(185, 0, 340, X), c.D(495, 0, 340, X), c.D(495, 0, 680 - k, X)))
    g("x", 440)(lambda c: (c.D(k, 0, 430 - k, X), c.D(440 - k, 0, 10 + k, X)))
    g("y", 450)(lambda c: (c.D(235, 0, k, X), c.D(145, DESC, 450 - k, X)))
    g("z", 400)(lambda c: (c.H(X - h, 8, 392), c.H(h, 0, 400), c.D(k, h, 392 - k, X - h)))

    # --- Türkçe ve birim işaretleri ---
    def plus(ch, base, *adds):
        W, out = res[base]
        c = G(w)
        for a in adds:
            a(c, W / 2)
        res[ch] = (W, out + c.out)

    def two(y):
        return lambda c, x: (c.dot(x - 105, y), c.dot(x + 105, y))

    def breve(y):
        return lambda c, x: c.add((x - 135, y + 130 + h), (x - 70, y + h), (x + 70, y + h), (x + 135, y + 130 + h))  # düz taban: ǧ ile karışmasın

    def ced(c, x):
        c.D(x - 35, -185, x + 15, -40)
    plus("ö", "o", two(610)); plus("ü", "u", two(610)); plus("Ö", "O", two(780)); plus("Ü", "U", two(780))
    plus("ğ", "g", breve(590)); plus("Ğ", "G", breve(760)); plus("İ", "I", lambda c, x: c.dot(x, 780))
    for a, b in ("çc", "şs", "ÇC", "ŞS"):
        plus(a, b, ced)
    g("µ", 450)(lambda c: (u(c), c.V(h, DESC, X)))

    def ohm(c):
        W, m, a = 600, 300, 112  # a: ayakların ortadan uzaklığı
        if c.rune:
            half = [(W, h), (m + a, h), (m + a, 120), (W - h - 8, 300), (W - h - 8, T - 185), (m + 115, T - h)]
            c.add(*half, *[(W - x, y) for x, y in half[::-1]])
        else:
            arc = c.E(8, 70, W - 8, T, -62, 242, 2)
            c.add((W, h), (m + a, h), (m + a, 95), *arc[1:-1], (m - a, 95), (m - a, h), (0, h))
    g("Ω", 600)(ohm)
    g("°", 260)(lambda c: c.O(0, 440, 260, T))

    # --- Göktürk: açılıştaki "Türk" için dört harf (yazıda sağdan sola dizilir) ---
    g("\U00010C45", 430)(lambda c: (c.V(h, 0, T), c.leg((h, 215), (375, 455), (330, 215), (425, -60))))
    g("\U00010C07", 430)(lambda c: (c.V(h, 0, T), c.add((h, T - 25), (430 - h, 330), (430 - h, T))))
    g("\U00010C3C", 540)(lambda c: (c.V(270, 0, 575), c.add((25, 545), (147, 655), (270, 545), (393, 655), (515, 545))))
    g("\U00010C1C", 430)(lambda c: (c.V(h, 0, T), c.add((h, T - h), (430 - h, T - h), (430 - h, 510)), c.add((h, 390), (430 - h, 390), (430 - h, 0))))

    # --- noktalama ---
    g(" ", 150)(lambda c: None)
    g(".", 2 * q)(lambda c: c.dot(q, 0))
    g(",", 2 * q)(lambda c: c.D(q - 30, -120, q, 2 * q))
    g(":", 2 * q)(lambda c: (c.dot(q, 60), c.dot(q, 360)))
    g(";", 2 * q)(lambda c: (c.D(q - 30, -120, q, 2 * q), c.dot(q, 360)))
    g("!", 2 * q)(lambda c: (c.dot(q, 0), c.V(q, 215, T)))
    g("?", 400)(lambda c: (c.add(*c.E(0, T - 380, 400, T, 160, -60), (195, 290), (195, 205)), c.dot(195, 0)))
    g("'", w)(lambda c: c.V(h, 470, T))
    g('"', w * 2 + 90)(lambda c: (c.V(h, 470, T), c.V(w + 90 + h, 470, T)))
    g("-", 300)(lambda c: c.H(280, 0, 300))
    g("_", 450)(lambda c: c.H(-60, 0, 450))
    g("+", 420)(lambda c: (c.H(290, 0, 420), c.V(210, 80, 500)))
    g("=", 420)(lambda c: (c.H(200, 0, 420), c.H(390, 0, 420)))
    g("*", 340)(lambda c: (c.V(170, 400, T), c.D(45, 455, 295, 645), c.D(295, 455, 45, 645)))
    g("/", 400)(lambda c: c.D(k, -60, 400 - k, T + 20))
    g("\\", 400)(lambda c: c.D(400 - k, -60, k, T + 20))
    g("|", w)(lambda c: c.V(h, -150, T + 50))
    g("(", 230)(lambda c: c.add(*c.E(0, -130, 420, T + 60, 102, 258, 2)))
    g(")", 230)(lambda c: c.add(*c.E(-190, -130, 230, T + 60, 78, -78, 2)))
    g("[", 220)(lambda c: c.add((220, T + 50 - h), (h, T + 50 - h), (h, -120 + h), (220, -120 + h)))
    g("]", 220)(lambda c: c.add((0, T + 50 - h), (220 - h, T + 50 - h), (220 - h, -120 + h), (0, -120 + h)))
    g("{", 270)(lambda c: (c.add((270, T + 50 - h), (90 + h, T + 50 - h), (90 + h, 315), (0, 315)), c.add((0, 315), (90 + h, 315), (90 + h, -120 + h), (270, -120 + h))))
    g("}", 270)(lambda c: (c.add((0, T + 50 - h), (180 - h, T + 50 - h), (180 - h, 315), (270, 315)), c.add((270, 315), (180 - h, 315), (180 - h, -120 + h), (0, -120 + h))))
    g("<", 400)(lambda c: c.add((390, 510), (70, 290), (390, 70)))
    g(">", 400)(lambda c: c.add((10, 510), (330, 290), (10, 70)))
    g("^", 380)(lambda c: (c.D(k, 430, 190, T), c.D(380 - k, 430, 190, T)))
    g("`", 170)(lambda c: c.D(120, 590, k, T + 20))
    g("~", 440)(lambda c: c.add((20, 235), (90, 325), (170, 330), (270, 250), (350, 255), (420, 345)))
    g("#", 520)(lambda c: (c.D(110, 0, 200, T), c.D(320, 0, 410, T), c.H(220, 0, 500), c.H(480, 20, 520)))
    s = w * 0.82
    def small(c, l, b):
        d = G(s)
        d.O(l, b, l + 270, b + 330)
        c.out += d.out
    g("%", 680)(lambda c: (small(c, 0, T - 330), small(c, 410, 0), c.D(175, 0, 505, T)))
    g("$", 480)(lambda c: (S(480, T)(c), c.V(240, -90, 40), c.V(240, T - 40, T + 90)))
    g("&", 570)(lambda c: (c.O(55, 360 - h, 385, T), c.add((175, 360), *c.E(0, 0, 440, 360 + h, 110, 330), (530 - h, 350)), c.D(570 - k, 0, 130, 470)))
    g("@", 760)(lambda c: (c.add(*c.E(0, -120, 760, 660, -62, -342), ), c.O(205, 85, 530, 450), c.add((530 - h, 450), (530 - h, 85 + h), (640, 85 + h), (760 - h, 270), (760 - h, 290))))
    return res


def build(family, style, w):
    G.rune = family == "daecer"
    gl = glyphs(w)
    names = {ch: "uni%04X" % ord(ch) for ch in gl}
    order = [".notdef"] + list(names.values())
    glyf, metrics = {}, {}
    pen = TTGlyphPen(None)
    glyf[".notdef"] = pen.glyph()
    metrics[".notdef"] = (500, 0)
    for ch, (width, contours) in gl.items():
        pen = TTGlyphPen(None)
        for c in contours:
            pts = [(round(x + SB), round(y)) for x, y in c]
            pen.moveTo(pts[0])
            for p in pts[1:]:
                pen.lineTo(p)
            pen.closePath()
        gg = pen.glyph()
        if gg.numberOfContours > 0:
            gg.flags[0] |= 0x40  # OVERLAP_SIMPLE: üst üste binen çizgiler tek parça boyanır
        glyf[names[ch]] = gg
        metrics[names[ch]] = (round(width + 2 * SB), 0)
    fb = FontBuilder(1000, isTTF=True)
    fb.setupGlyphOrder(order)
    fb.setupCharacterMap({ord(c): n for c, n in names.items()})
    fb.setupGlyf(glyf)
    fb.setupHorizontalMetrics({n: (a, fb.font["glyf"][n].xMin if fb.font["glyf"][n].numberOfContours else 0) for n, (a, _) in metrics.items()})
    fb.setupHorizontalHeader(ascent=920, descent=-220)
    fb.setupNameTable({"familyName": family, "styleName": style, "uniqueFontIdentifier": family + "-" + style,
                       "fullName": family + " " + style, "psName": family + "-" + style, "version": "Version 0.1"})
    fb.setupOS2(sTypoAscender=920, sTypoDescender=-220, usWinAscent=920, usWinDescent=220, usWeightClass=700 if style == "Bold" else 400)
    fb.setupPost()
    OUT.mkdir(exist_ok=True)
    fb.save(OUT / f"{family}-{style}.ttf")


if __name__ == "__main__":
    for family in ("walcf", "daecer"):
        build(family, "Regular", 74)
        build(family, "Medium", 94)
        build(family, "Bold", 122)
