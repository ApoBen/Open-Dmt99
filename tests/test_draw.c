// SPDX-License-Identifier: GPL-3.0-or-later
#include "../ui/draw.h"
#include "../ui/fonts.h"
#include "../ui/lang.h"
#include "../ui/theme.h"
#include "../ui/ui.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static ui_t u;
static uint16_t *shot(int h) {
    uint16_t *o = malloc(LCD_W * LCD_H * 2);
    for (int y = 0; y < LCD_H; y += h) {
        band_t b = {malloc(LCD_W * h * 2), y, h};
        memset(b.px, 0xA5, LCD_W * h * 2); // her piksel boyanmalı
        ui_draw(&u, &b, 1000);
        memcpy(o + y * LCD_W, b.px, LCD_W * h * 2); free(b.px);
    }
    return o;
}
static int same(uint16_t *a, uint16_t *b) { int r = !memcmp(a, b, LCD_W * LCD_H * 2); free(a); free(b); return r; }
static int count(uint16_t c) { uint16_t *a = shot(24); int n = 0; for (int i = 0; i < LCD_W * LCD_H; i++) n += a[i] == c; free(a); return n; }
// dr_card ve dr_pill'i tek bir kart çizimiyle doğrudan çağırır (ekran verisi yok, yalnızca d->b kullanılır)
static uint16_t *card_shot(int h) {
    uint16_t *o = malloc(LCD_W * LCD_H * 2);
    memset(o, 0xA5, LCD_W * LCD_H * 2);
    dc_t d = {&u, NULL, &themes[0], &fontsets[0], 0};
    for (int y = 0; y < LCD_H; y += h) {
        band_t b = {o + y * LCD_W, y, h};
        d.b = &b;
        dr_card(&d, 20, 30, 120, 60, 0x1234);
        dr_pill(&d, 160, 30, 100, 20, 0x4321);
    }
    return o;
}
// Düşük ve dar şekiller (h < 2r, w < 2r): r kırpılır, çizim yalnızca dikdörtgen içinde kalır
static uint16_t *small_shot(int bh) {
    uint16_t *o = malloc(LCD_W * LCD_H * 2);
    memset(o, 0xA5, LCD_W * LCD_H * 2);
    dc_t d = {&u, NULL, &themes[0], &fontsets[0], 0};
    for (int y = 0; y < LCD_H; y += bh) {
        band_t b = {o + y * LCD_W, y, bh};
        d.b = &b;
        dr_card(&d, 20, 100, 60, 6, 0x1234);
        dr_pill(&d, 200, 100, 80, 6, 0x4321);
        dr_card(&d, 300, 150, 4, 6, 0x5555);
    }
    return o;
}
int main(void) {
    settings_t s; settings_default(&s);
    reading_t r = {RD_OK, 1235, 2, MD_VDC, UN_V, true, false, false};
    for (int th = 0; th < THEME_N; th++) for (int sc = 0; sc < 4; sc++) {
        s.theme = (uint8_t)th; ui_init(&u, &s); u.battery = 82; ui_feed(&u, &r, 900); u.screen = (uint8_t)sc;
        assert(same(shot(24), shot(240))); assert(count(0xA5A5) == 0); assert(count(themes[th].bg) > 20000);
    }
    s.theme = 0; ui_init(&u, &s); u.battery = 82;
    uint16_t *none = shot(24); ui_feed(&u, &r, 900); uint16_t *ok = shot(24);
    r.st = RD_OL; ui_feed(&u, &r, 910); uint16_t *ol = shot(24);
    assert(memcmp(none, ok, LCD_W * LCD_H * 2) && memcmp(ok, ol, LCD_W * LCD_H * 2)); free(none); free(ok); free(ol);
    // şarj ekranı ölçümden bağımsız
    u.screen = SCR_CHARGE; uint16_t *c1 = shot(24); u.r.value = 4321; u.r.st = RD_OK; u.have = true; assert(same(c1, shot(24)));
    // kısa devre şeridi
    ui_init(&u, &s); r = (reading_t){RD_OK, 2, 3, MD_DIODE, UN_V, false, false, false}; ui_feed(&u, &r, 900); assert(count(themes[0].warn) > 14000);
    r.value = 612; ui_feed(&u, &r, 950); assert(count(themes[0].warn) == 0);
    // dil, font ve seçim ekranı değiştirir
    u.screen = SCR_MENU; uint16_t *m = shot(24); u.set.font = 1; assert(same(m, shot(24)) == 0);
    m = shot(24); u.set.lang = 1; assert(same(m, shot(24)) == 0); m = shot(24); u.sel = 3; assert(same(m, shot(24)) == 0);
    // en geniş değer sol kenara değmez; sağ kenar da boş
    ui_init(&u, &s); r = (reading_t){RD_OK, -9999, 1, MD_VDC, UN_MV, true, false, false}; ui_feed(&u, &r, 900); uint16_t *a = shot(24);
    for (int y = 60; y < 170; y++) for (int x = 0; x < 6; x++) assert(a[y * LCD_W + x] == themes[0].bg && a[y * LCD_W + 319 - x] == themes[0].bg);
    free(a);
    // True RMS etiketi yalnızca AC modlarında
    for (int m = MD_VDC; m <= MD_AAC; m++) for (int sc = 0; sc < 2; sc++) {
        ui_init(&u, &s); r = (reading_t){RD_OK, 1000, 2, (uint8_t)m, UN_V, true, false, false}; ui_feed(&u, &r, 900); u.screen = (uint8_t)sc;
        int x0 = 16 + gfx_text_w(&fontsets[0].m, tr(0, STR_MODE_AUTO + m)), n = 0; a = shot(24);
        for (int y = 8; y < 28; y++) for (int x = x0; x < 190; x++) n += a[y * LCD_W + x] == themes[0].dim;
        free(a); assert((n > 10) == (m == MD_VAC || m == MD_AAC));
    }
    // ölçülüyor yazısı görünür ve saniye ilerledikçe değişir
    for (int sc = 0; sc < 2; sc++) {
        ui_init(&u, &s); r = (reading_t){RD_BUSY, 0, 0, MD_CAP, UN_UF, true, false, false}; ui_feed(&u, &r, 900); u.screen = (uint8_t)sc;
        a = shot(24); u.t_busy = 900u - 3000u; uint16_t *c = shot(24); assert(!same(a, c));
    }
    // canlı uç ekranı: yalnızca V girişi dolu, uyarı rengi yalnızca algılayınca
    for (int live = 0; live < 2; live++) {
        ui_init(&u, &s); r = (reading_t){RD_OK, live, 0, MD_LIVE, UN_NONE, false, false, false}; ui_feed(&u, &r, 900);
        a = shot(24);
#define PX(x, y) a[(y) * LCD_W + (x)]
        assert(PX(58, 186) == themes[0].acc && PX(26, 186) == themes[0].bg && PX(26, 214) == themes[0].bg && PX(58, 214) == themes[0].bg);
        assert(PX(26, 179) == themes[0].dim && PX(100, 118) == themes[0].dim && PX(230, 118) == (live ? themes[0].warn : themes[0].dim));
        free(a); assert((count(themes[0].warn) > 0) == live);
        uint16_t *g1 = shot(24); u.screen = SCR_GRAPH; assert(same(g1, shot(24)));
    }
    // grafik: sabit ve uç değerler taşmaz
    u.screen = SCR_GRAPH; u.nhist = 60; for (int i = 0; i < 60; i++) u.hist[i] = 5; free(shot(24));
    for (int i = 0; i < 60; i++) u.hist[i] = i & 1 ? 99990000 : -99990000;
    a = shot(24); for (int y = 124; y < 144; y++) for (int x = 60; x < 230; x++) assert(a[y * LCD_W + x] != themes[0].acc); free(a);
    u.nhist = 1; free(shot(24)); u.nhist = 0; free(shot(24));
    // B: Mod listeli ekran (sol kenar çubuğu vurgulu, bant uyumlu)
    settings_default(&s); s.view = VIEW_LIST; ui_init(&u, &s); u.battery = 82;
    r = (reading_t){RD_OK, 1235, 2, MD_VDC, UN_V, true, false, true}; ui_feed(&u, &r, 900);
    assert(same(shot(24), shot(240)));
    a = shot(24); assert(PX(4, 4) == themes[0].acc && PX(4, 50) == themes[0].pan && PX(100, 4) == themes[0].bg); free(a);
    // Büyük ölçüm: en geniş değerler ve HV/HOLD/Oto-Tut/REL bantlı çizimde tam ekranla aynı
    settings_default(&s); s.view = VIEW_BIG; ui_init(&u, &s); u.battery = 82;
    reading_t big[] = {
        {RD_OK, -8888, 3, MD_VDC, UN_V, true, false, false},   // -8.888 V
        {RD_OL, 0, 0, MD_VDC, UN_V, true, false, false},       // OL
        {RD_BUSY, 0, 0, MD_CAP, UN_UF, true, false, false},    // ----
        {RD_OK, 6000, 2, MD_VDC, UN_V, true, true, false},     // 60.00 V, HV ve HOLD
    };
    for (int i = 0; i < 4; i++) {
        ui_init(&u, &s); u.battery = 82; ui_feed(&u, &big[i], 900);
        assert(same(shot(24), shot(240)));
        a = shot(24); assert(count(themes[0].bg) > 20000); free(a);
    }
    ui_init(&u, &s); u.battery = 82; ui_feed(&u, &big[3], 900);
    assert(count(themes[0].warn) > 0);
    ui_init(&u, &s); u.battery = 82; ui_feed(&u, &big[0], 900); u.rel_on = true;
    assert(same(shot(24), shot(240)));
    // kısa devre (diyot 0.002 V): alt satırda uyarı rengi var; HOLD ile birlikte iki etiket de görünür, bantlı = tam ekran
    for (int st = 0; st < STYLE_N; st++) for (int hold = 0; hold < 2; hold++) {
        reading_t sr = {RD_OK, 2, 3, MD_DIODE, UN_V, false, hold != 0, false};
        settings_default(&s); s.view = VIEW_BIG; s.style = (uint8_t)st; ui_init(&u, &s); u.battery = 82; ui_feed(&u, &sr, 900);
        assert(same(shot(24), shot(240)));
        a = shot(24);
        int warn_low = 0, acc_low = 0;
        for (int y = 216; y < 240; y++) for (int x = 0; x < LCD_W; x++) {
            warn_low += a[y * LCD_W + x] == themes[0].warn;
            acc_low += a[y * LCD_W + x] == themes[0].acc;
        }
        assert(warn_low > 0 && (acc_low > 0) == hold);
        free(a);
    }
    // SHORT ve en uzun durum etiketi (HOLD/REL/Oto-Tut) her dil ve fontta 320 px'e sığar (Material hap payı dahil)
    for (int l = 0; l < LANG_N; l++) for (int f = 0; f < FONT_N; f++) {
        int wl = 0;
        const int ids[] = {STR_HV, STR_AHOLD, STR_REL, STR_HOLD};
        for (int i = 0; i < 4; i++) { int w = gfx_text_w(&fontsets[f].m, tr(l, ids[i])); if (w > wl) wl = w; }
        assert(gfx_text_w(&fontsets[f].m, tr(l, STR_SHORT)) + 16 + 12 + wl + 16 <= LCD_W);
    }
    // negatif değer (eksi xl ile önde): bantlı = tam ekran; değer 2..319 dışına taşmaz
    for (int st = 0; st < STYLE_N; st++) {
        settings_default(&s); s.view = VIEW_BIG; s.style = (uint8_t)st; ui_init(&u, &s); u.battery = 82; ui_feed(&u, &big[0], 900);
        assert(same(shot(24), shot(240)));
        a = shot(24);
        for (int y = 36; y < 212; y++) assert(PX(0, y) == themes[0].bg && PX(1, y) == themes[0].bg && PX(318, y) == themes[0].bg && PX(319, y) == themes[0].bg);
        free(a);
    }
    // Material kart ve hap: bantlı çizim tam ekranla aynı, köşe pikseli arka planda kalır
    uint16_t *cf = card_shot(240), *c24 = card_shot(24), *k1 = card_shot(1);
    assert(!memcmp(cf, c24, LCD_W * LCD_H * 2) && !memcmp(cf, k1, LCD_W * LCD_H * 2));
    assert(cf[30 * LCD_W + 20] == 0xA5A5 && cf[30 * LCD_W + 30] == 0x1234 && cf[40 * LCD_W + 200] == 0x4321);
    free(cf); free(c24); free(k1);
    uint16_t *sf = small_shot(240), *s24 = small_shot(24), *s1 = small_shot(1);
    assert(!memcmp(sf, s24, LCD_W * LCD_H * 2) && !memcmp(sf, s1, LCD_W * LCD_H * 2));
    for (int i = 0; i < LCD_W * LCD_H; i++) if (sf[i] != 0xA5A5) { // yalnızca üç şeklin içi boyanmış olmalı
        int x = i % LCD_W, y = i / LCD_W;
        assert((y >= 100 && y < 106 && ((x >= 20 && x < 80) || (x >= 200 && x < 280))) || (y >= 150 && y < 156 && x >= 300 && x < 304));
    }
    assert(sf[103 * LCD_W + 50] == 0x1234 && sf[103 * LCD_W + 240] == 0x4321 && sf[152 * LCD_W + 302] == 0x5555);
    free(sf); free(s24); free(s1);
    // her görünüm × iki stil × 9 tema × ekran: bantlı = tam ekran; Material Klasikten farklı
    reading_t mr[3] = {
        {RD_OK, 1235, 2, MD_VAC, UN_V, true, false, false},
        {RD_OK, 6000, 2, MD_VDC, UN_V, true, true, false},   // HV ve HOLD
        {RD_OK, 1, 0, MD_LIVE, UN_NONE, false, false, false},
    };
    for (int st = 0; st < STYLE_N; st++) for (int th = 0; th < THEME_N; th++) for (int v = 0; v < VIEW_N; v++)
        for (int sc = 0; sc < 5; sc++) for (int i = 0; i < 3; i++) {
            settings_default(&s); s.style = (uint8_t)st; s.theme = (uint8_t)th; s.view = (uint8_t)v;
            ui_init(&u, &s); u.battery = 82; ui_feed(&u, &mr[i], 900); u.screen = (uint8_t)sc;
            assert(same(shot(24), shot(240)));
        }
    settings_default(&s); s.view = VIEW_MAIN; ui_init(&u, &s); u.battery = 82; ui_feed(&u, &mr[1], 900);
    uint16_t *kl = shot(24); s.style = STYLE_MATERIAL; ui_init(&u, &s); u.battery = 82; ui_feed(&u, &mr[1], 900);
    uint16_t *ms = shot(24); assert(memcmp(kl, ms, LCD_W * LCD_H * 2) != 0); free(kl); free(ms);
    puts("test_draw OK");
}
