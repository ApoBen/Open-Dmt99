// SPDX-License-Identifier: GPL-3.0-or-later
#include "hw.h"
#include "../ui/fonts.h"
#include "../ui/theme.h"

// Ondalık sayıyı p'ye yazar, yazılan son konumu verir
static char *dec(char *p, uint32_t v) {
    char t[10];
    int n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n) *p++ = t[--n];
    return p;
}

// n baytı iki haneli büyük harf hex olarak, boşlukla ayırarak yazar
static void hexs(char *p, const uint8_t *d, int n) {
    static const char h[] = "0123456789ABCDEF";
    for (int i = 0; i < n; i++) {
        if (i) *p++ = ' ';
        *p++ = h[d[i] >> 4];
        *p++ = h[d[i] & 15];
    }
    *p = 0;
}

void diag_draw(const diag_t *d, band_t *b) {
    static const char *const ad[6] = {"PC8", "PC9", "PC10", "PC11", "PC12", "PC2"};
    const theme_t *t = &themes[0];
    const fontset_t *f = &fontsets[FONT_WALCF];
    char s[24], *e;
    gfx_rect(b, 0, 0, LCD_W, LCD_H, t->bg);
    gfx_text(b, &f->l, 14, 25, "Sınama", t->fg, t->bg);
    e = dec(s, d->seconds);
    *e++ = ' '; *e++ = 's'; *e = 0;
    gfx_text(b, &f->m, 306 - gfx_text_w(&f->m, s), 25, s, t->dim, t->bg); // sağa yaslı
    for (int i = 0; i < 6; i++) { // tuş kutuları
        int x = 14 + i * 49, on = d->keys >> i & 1, sn = d->seen >> i & 1;
        uint16_t c = on ? t->acc : sn ? t->warn : t->pan;
        gfx_rect(b, x, 40, 44, 30, c);
        if (on && sn) gfx_rect(b, x, 67, 44, 3, t->warn); // hem basılı hem görülmüş
        gfx_text(b, &f->s, x + (44 - gfx_text_w(&f->s, ad[i])) / 2, 60, ad[i], on || sn ? t->bg : t->fg, c);
    }
    gfx_text(b, &f->m, 14, 98, "PA8 (şarj?)", t->fg, t->bg);
    gfx_text(b, &f->m, 160, 98, d->pa8 ? "1" : "0", d->pa8 ? t->acc : t->dim, t->bg);
    gfx_text(b, &f->m, 14, 122, "Pil", t->fg, t->bg);
    e = dec(s, d->battery_mv);
    *e++ = ' '; *e++ = 'm'; *e++ = 'V'; *e = 0;
    gfx_text(b, &f->m, 160, 122, s, t->fg, t->bg);
    gfx_text(b, &f->m, 14, 146, "Paket", t->fg, t->bg);
    *dec(s, d->packets) = 0;
    gfx_text(b, &f->m, 160, 146, s, t->fg, t->bg);
    int n = d->len > 13 ? 13 : d->len; // paket baytları, en çok 13
    if (!n) gfx_text(b, &f->m, 14, 170, "--", t->dim, t->bg);
    else {
        hexs(s, d->pkt, n > 7 ? 7 : n);
        gfx_text(b, &f->m, 14, 170, s, t->acc, t->bg);
        if (n > 7) {
            hexs(s, d->pkt + 7, n - 7);
            gfx_text(b, &f->m, 14, 192, s, t->acc, t->bg);
        }
    }
    gfx_text(b, &f->s, 14, 226, "Kapatmak için bir tuşa 3 s basın", t->dim, t->bg);
}
