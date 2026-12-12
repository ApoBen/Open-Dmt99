// SPDX-License-Identifier: GPL-3.0-or-later
#include "gfx.h"
#include <stddef.h>

// Tek piksel: bant dışına ve ekran dışına çizme.
static void put_px(band_t *b, int x, int y, uint16_t c) {
    if (x < 0 || x >= LCD_W) return;
    int ly = y - b->y0;
    if (ly < 0 || ly >= b->h) return;
    b->px[ly * LCD_W + x] = c;
}

void gfx_rect(band_t *b, int x, int y, int w, int h, uint16_t c) {
    if (w <= 0 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (x + w > LCD_W) w = LCD_W - x;
    int top = y < b->y0 ? b->y0 : y;
    int bot = y + h > b->y0 + b->h ? b->y0 + b->h : y + h;
    for (int yy = top; yy < bot; yy++) {
        uint16_t *p = b->px + (yy - b->y0) * LCD_W + x;
        for (int n = w; n > 0; n--) *p++ = c;
    }
}

void gfx_line(band_t *b, int x0, int y0, int x1, int y1, uint16_t c) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    int sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0;
    int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        put_px(b, x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

// UTF-8 çözücü: geçerli diziyi tüketir, bozuk başlangıç baytını TEK bayt atlar.
static uint32_t utf8_next(const char **s) {
    const uint8_t *p = (const uint8_t *)*s;
    uint8_t c = *p;
    if (c == 0) return 0;
    int n;
    uint32_t cp;
    if (c < 0x80) { *s += 1; return c; }
    else if ((c & 0xE0) == 0xC0) { n = 1; cp = c & 0x1F; }
    else if ((c & 0xF0) == 0xE0) { n = 2; cp = c & 0x0F; }
    else if ((c & 0xF8) == 0xF0) { n = 3; cp = c & 0x07; }
    else { *s += 1; return 0xFFFFFFFF; } // bozuk bayt
    for (int i = 0; i < n; i++) {
        uint8_t cc = p[1 + i];
        if ((cc & 0xC0) != 0x80) { *s += 1; return 0xFFFFFFFF; } // eksik kuyruk
        cp = (cp << 6) | (cc & 0x3F);
    }
    *s += 1 + n;
    return cp;
}

// cp'ye ikili arama; eşik = cp'yi karşılayan ilk glyph, yoksa NULL.
static const glyph_t *find_glyph(const font_t *f, uint32_t cp) {
    int lo = 0, hi = (int)f->n;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (f->g[mid].cp < cp) lo = mid + 1;
        else hi = mid;
    }
    if (lo < (int)f->n && f->g[lo].cp == cp) return &f->g[lo];
    return NULL;
}

int gfx_text(band_t *b, const font_t *f, int x, int base, const char *utf8, uint16_t fg, uint16_t bg) {
    int pen = x;
    const char *s = utf8;
    (void)bg; // kaynak piksel bantta hazır, arka plan yeniden karıştırılmaz
    uint32_t cp;
    while ((cp = utf8_next(&s)) != 0) {
        const glyph_t *g = find_glyph(f, cp);
        if (!g) continue; // eksik glyph atlanır
        int stride = (g->w + 1) / 2;
        const uint8_t *gp = f->px + g->off;
        int left = pen + g->x;
        int top = base - g->y; // y: tabandan yukarı; negatifse (ör. 'ğ') tabanın altına iner
        for (int row = 0; row < g->h; row++) {
            int y = top + row;
            if (y < b->y0) continue;
            if (y >= b->y0 + b->h) break;
            int ly = y - b->y0;
            for (int col = 0; col < g->w; col++) {
                int xx = left + col;
                if (xx < 0 || xx >= LCD_W) continue;
                uint8_t byte = gp[row * stride + col / 2];
                int a = (col % 2 == 0) ? byte >> 4 : byte & 0x0F;
                if (a == 0) continue;
                uint16_t dst = b->px[ly * LCD_W + xx];
                int r1 = fg >> 11, g1 = fg >> 5 & 63, b1 = fg & 31;
                int r2 = dst >> 11, g2 = dst >> 5 & 63, b2 = dst & 31;
                int r = (r1 * a + r2 * (15 - a) + 7) / 15;
                int gg = (g1 * a + g2 * (15 - a) + 7) / 15;
                int bb = (b1 * a + b2 * (15 - a) + 7) / 15;
                b->px[ly * LCD_W + xx] = (uint16_t)((r << 11) | (gg << 5) | bb);
            }
        }
        pen += g->adv;
    }
    return pen;
}

int gfx_text_w(const font_t *f, const char *utf8) {
    int pen = 0;
    const char *s = utf8;
    uint32_t cp;
    while ((cp = utf8_next(&s)) != 0) {
        const glyph_t *g = find_glyph(f, cp);
        if (g) pen += g->adv;
    }
    return pen;
}