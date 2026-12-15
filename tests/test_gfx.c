// SPDX-License-Identifier: GPL-3.0-or-later
#include "../ui/gfx.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// 'A': 3x2, satırlar F08 / 0F0.  'ğ' (U+011F): 1x1 dolu, taban çizgisinin 1 altına iner.
// tools/rle.py biçimi: F0 00 8 00 F0 00 (+ dolgu), ğ: F0
static const uint8_t px[] = {0xF0, 0x00, 0x80, 0x0F, 0x00, 0x00, 0xF0};
static const glyph_t gl[] = {{'A', 0, 3, 2, 1, 2, 5}, {0x11F, 6, 1, 1, 0, 0, 4}};
static const font_t fnt = {gl, 2, px};

// Ekranı h yüksekliğinde bantlarla çizer; her bant tam boyutta ayrı malloc, taşmayı ASan yakalar.
static uint16_t *render(int h, void (*scene)(band_t *)) {
    uint16_t *out = malloc(LCD_W * LCD_H * 2);
    for (int y = 0; y < LCD_H; y += h) {
        band_t b = {malloc(LCD_W * h * 2), y, h};
        memset(b.px, 0, LCD_W * h * 2);
        scene(&b);
        memcpy(out + y * LCD_W, b.px, LCD_W * h * 2);
        free(b.px);
    }
    return out;
}
static void scene(band_t *b) {
    gfx_rect(b, 10, 20, 50, 60, 0x1234);
    gfx_rect(b, -5, -5, 10, 10, 0x0F0F);
    gfx_rect(b, 310, 230, 100, 100, 0x00F0);
    gfx_rect(b, 400, 10, 5, 5, 0xFFFF);
    gfx_rect(b, 10, 10, 0, 5, 0xFFFF);
    gfx_rect(b, 10, 10, -3, 5, 0xFFFF);
    gfx_line(b, 100, 10, 200, 200, 0xFFFF);
    gfx_line(b, 200, 60, 100, 60, 0xAAAA);
    gfx_line(b, -50, -50, 400, 300, 0x5555);
    gfx_text(b, &fnt, 150, 25, "AA\xC4\x9F", 0xFFFF, 0x0000);
    gfx_text(b, &fnt, -2, 1, "A", 0xFFFF, 0);
    gfx_text(b, &fnt, 318, 240, "A", 0xFFFF, 0);
}
#define AT(p, x, y) ((p)[(y) * LCD_W + (x)])
static void text_only(band_t *b) { gfx_text(b, &fnt, 10, 50, "A\xC4\x9F", 0xFFFF, 0x0000); }
static void lines(band_t *b) { gfx_line(b, 5, 5, 8, 5, 1); gfx_line(b, 20, 9, 20, 6, 2); gfx_line(b, 30, 30, 33, 33, 3); }

int main(void) {
    uint16_t *whole = render(LCD_H, scene), *bands = render(BAND_H, scene), *thin = render(1, scene);
    assert(!memcmp(whole, bands, LCD_W * LCD_H * 2));
    assert(!memcmp(whole, thin, LCD_W * LCD_H * 2));
    assert(AT(whole, 10, 79) == 0x1234 && AT(whole, 59, 20) == 0x1234);
    assert(AT(whole, 60, 20) != 0x1234 && AT(whole, 10, 80) != 0x1234);
    assert(AT(whole, 319, 239) == 0x00F0);

    uint16_t *t = render(BAND_H, text_only);
    assert(AT(t, 11, 48) == 0xFFFF && AT(t, 12, 48) == 0 && AT(t, 12, 49) == 0xFFFF);
    uint16_t half = AT(t, 13, 48); // 8/15 kapsama: her kanal ayrı karışır
    assert((half >> 11) >= 16 && (half >> 11) <= 17);
    assert((half >> 5 & 63) >= 33 && (half >> 5 & 63) <= 34);
    assert((half & 31) >= 16 && (half & 31) <= 17);
    assert(AT(t, 15, 50) == 0xFFFF);

    uint16_t *l = render(BAND_H, lines);
    assert(AT(l, 5, 5) == 1 && AT(l, 8, 5) == 1 && AT(l, 9, 5) == 0);
    assert(AT(l, 20, 6) == 2 && AT(l, 20, 9) == 2);
    assert(AT(l, 30, 30) == 3 && AT(l, 31, 31) == 3 && AT(l, 33, 33) == 3);

    assert(gfx_text_w(&fnt, "") == 0);
    assert(gfx_text_w(&fnt, "A\xC4\x9F") == 9);
    assert(gfx_text_w(&fnt, "A?A") == 10);         // fontta olmayan atlanır
    assert(gfx_text_w(&fnt, "A\xC4") == 5);        // yarım kalan dizi
    assert(gfx_text_w(&fnt, "\xC4" "A") == 5);     // bozuk bayt sonraki harfi yutmaz
    assert(gfx_text_w(&fnt, "\x9F\xFF" "A") == 5);
    assert(gfx_text_w(&fnt, "\xF0\x9F\x98\x80" "A") == 5); // emoji atlanır
    free(whole); free(bands); free(thin); free(t); free(l);
    puts("test_gfx OK");
}
