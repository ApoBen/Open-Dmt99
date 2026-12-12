// SPDX-License-Identifier: GPL-3.0-or-later
#include "fonts.h"
#include "lang.h"
#include "logo.h"
#include "theme.h"
#include "ui.h"

static void mid(band_t *b, const font_t *f, int base, const char *s, uint16_t fg, uint16_t bg) {
    gfx_text(b, f, (LCD_W - gfx_text_w(f, s)) / 2, base, s, fg, bg);
}

// 30*sin(6*pi*(x-160)/320)*exp(-((x-160)/125)^2)
static const int8_t wave[LCD_W] = {
    0, 0, -1, -1, -1, -2, -2, -3, -3, -4, -4, -4, -5, -5, -6, -6, -6, -7, -7, -8,
    -8, -8, -9, -9, -9, -9, -9, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -9, -9, -9,
    -8, -8, -8, -7, -7, -6, -5, -5, -4, -3, -3, -2, -1, 0, 1, 1, 2, 3, 4, 5,
    6, 7, 8, 9, 10, 11, 12, 12, 13, 14, 15, 16, 16, 17, 18, 18, 19, 19, 19, 20,
    20, 20, 20, 20, 20, 20, 20, 20, 19, 19, 18, 18, 17, 16, 15, 15, 14, 13, 11, 10,
    9, 8, 7, 5, 4, 2, 1, 0, -2, -3, -5, -6, -8, -9, -11, -12, -14, -15, -17, -18,
    -19, -20, -21, -23, -24, -24, -25, -26, -27, -27, -28, -28, -28, -29, -29, -29, -29, -28, -28, -28,
    -27, -26, -26, -25, -24, -23, -22, -21, -19, -18, -17, -15, -14, -12, -10, -9, -7, -5, -4, -2,
    0, 2, 4, 5, 7, 9, 10, 12, 14, 15, 17, 18, 19, 21, 22, 23, 24, 25, 26, 26,
    27, 28, 28, 28, 29, 29, 29, 29, 28, 28, 28, 27, 27, 26, 25, 24, 24, 23, 21, 20,
    19, 18, 17, 15, 14, 12, 11, 9, 8, 6, 5, 3, 2, 0, -1, -2, -4, -5, -7, -8,
    -9, -10, -11, -13, -14, -15, -15, -16, -17, -18, -18, -19, -19, -20, -20, -20, -20, -20, -20, -20,
    -20, -20, -19, -19, -19, -18, -18, -17, -16, -16, -15, -14, -13, -12, -12, -11, -10, -9, -8, -7,
    -6, -5, -4, -3, -2, -1, -1, 0, 1, 2, 3, 3, 4, 5, 5, 6, 7, 7, 8, 8,
    8, 9, 9, 9, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 9, 9, 9, 9, 9, 8,
    8, 8, 7, 7, 6, 6, 6, 5, 5, 4, 4, 4, 3, 3, 2, 2, 1, 1, 1, 0,
};

// Soldan sağa, 600 ms'de çizilir.
static void draw_wave(band_t *b, const theme_t *t, int y, uint32_t ms) {
    int end = ms < 600 ? (int)(ms * (LCD_W - 1) / 600) : LCD_W - 1;
    gfx_rect(b, 0, y, LCD_W, 1, t->line);
    for (int x = 0; x < end; x++)
        for (int k = 0; k < 2; k++) gfx_line(b, x, y - wave[x] + k, x + 1, y - wave[x + 1] + k, t->acc);
}

void ui_splash(const ui_t *u, band_t *b, uint32_t ms) {
    const theme_t *t = &themes[u->set.theme];
    const fontset_t *f = &fontsets[FONT_DAECER]; // açılış her zaman daecer
    gfx_rect(b, 0, 0, LCD_W, LCD_H, t->bg);
    if (u->set.splash == SPLASH_WAVE) {
        mid(b, &f->xl, 106, "DMT-99", t->fg, t->bg);
        draw_wave(b, t, 158, ms);
    } else {
        int x = (LCD_W - LOGO_W) / 2 + 2;
        draw_wave(b, t, 86, ms);
        gfx_text(b, &logo, x, 134, "A", t->bg, t->bg);
        gfx_text(b, &logo, x, 134, "B", t->acc, t->bg);
        gfx_text(b, &logo, x, 134, "C", t->fg, t->bg);
        // "Türk": gfx_text soldan sağa dizdiği için harfler ters sırada
        mid(b, &f->xl, 206, "\U00010C1C\U00010C3C\U00010C07\U00010C45", t->acc, t->bg);
    }
    mid(b, &f->s, 231, tr(u->set.lang, STR_OPEN_FW), t->dim, t->bg);
}
