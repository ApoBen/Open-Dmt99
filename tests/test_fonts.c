// SPDX-License-Identifier: GPL-3.0-or-later
#include "../ui/fonts.h"
#include "../ui/lang.h"
#include "../ui/theme.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int has(const font_t *f, uint32_t cp) {
    for (int i = 0; i < f->n; i++)
        if (f->g[i].cp == cp) return 1;
    return 0;
}
static uint32_t next(const char **s) { // kaynaktaki metinler geçerli UTF-8, en çok 2 bayt
    unsigned char a = (unsigned char)*(*s)++;
    return a < 0x80 ? a : (uint32_t)(a & 31) << 6 | ((unsigned char)*(*s)++ & 63);
}
static void need(const font_t *f, const char *s) {
    while (*s) {
        uint32_t c = next(&s);
        if (!has(f, c)) { printf("eksik U+%04X\n", (unsigned)c); assert(0); }
    }
}
static void check(const fontset_t *F) {
    const font_t *all[] = {&F->s, &F->m, &F->l, &F->u, &F->xl, &F->xxl, &F->big};
    for (int k = 0; k < 7; k++)
        for (int i = 0; i < all[k]->n; i++) {
            const glyph_t *g = &all[k]->g[i];
            assert(!i || g->cp > g[-1].cp);
            assert(g->adv > 0);
            assert(g->cp == ' ' || (g->w > 0 && g->h > 0));
            // boş kenar satırı/sütunu bırakılmaz: üst satırda en az bir dolu piksel
            int ink = g->cp == ' ';
            const uint8_t *p = all[k]->px + g->off;
            for (int n = 0, c = 0; !ink && c < g->w; n++) { // tools/rle.py: 0 ve 15'ten sonra koşu nibble'ı
                int a = n & 1 ? p[n / 2] & 15 : p[n / 2] >> 4;
                if (a) ink = 1;
                else c += 1 + (++n & 1 ? p[n / 2] & 15 : p[n / 2] >> 4);
            }
            assert(ink);
        }
    for (int k = 0; k < 3; k++) {
        for (uint32_t c = 32; c < 127; c++) assert(has(all[k], c));
        need(all[k], "çğıöşüÇĞİÖŞÜΩµ°");
        for (int l = 0; l < LANG_N; l++)
            for (int i = 0; i < STR_N; i++) { assert(*tr(l, i)); need(all[k], tr(l, i)); }
    }
    need(all[3], "VAFHzCmkMnsµΩ%°");
    need(all[4], "0123456789.-OL %DMT");
    assert(has(all[4], 0x10C45) && has(all[4], 0x10C07) && has(all[4], 0x10C3C) && has(all[4], 0x10C1C));
    need(all[5], "0123456789.-OL %");
    for (int k = 0; k < 7; k++)
        if (has(all[k], '0')) assert(gfx_text_w(all[k], "1111") == gfx_text_w(all[k], "8888"));
    assert(gfx_text_w(all[5], "-999.9") <= 240); // birime yer kalmalı
    need(all[6], "0123456789.-OL %");
    assert(gfx_text_w(all[6], "8.888") <= 312); // Büyük görünüm: rakam tek başına sığmalı
    assert(gfx_text_w(&F->xl, "-") + gfx_text_w(all[6], "8.888") <= 318); // negatif: eksi xl ile önde, 2..319 arası
    for (const char *u[] = {"MHz", "kHz", "MΩ", "kΩ", "µA", "mA", "nF", "µF", "mF", "°C"}, **q = u; q < u + 10; q++)
        assert(gfx_text_w(all[5], "999.9") + 8 + gfx_text_w(all[3], *q) <= 300);
}
int main(void) {
    for (int i = 0; i < FONT_N; i++) check(&fontsets[i]);
    for (int i = 0; i < THEME_N; i++) assert(themes[i].fg != themes[i].bg && themes[i].warn != themes[i].bg);
    puts("test_fonts OK");
}
