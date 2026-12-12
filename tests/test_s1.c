// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw_test.h"
static uint16_t p1[LCD_W * LCD_H], p2[LCD_W * LCD_H];
static band_t b1 = {p1, 0, LCD_H}, b2 = {p2, 0, LCD_H};
static void clear(void) { gfx_rect(&b1, 0, 0, LCD_W, LCD_H, themes[0].bg); gfx_rect(&b2, 0, 0, LCD_W, LCD_H, themes[0].bg); }
#define EQ() do { assert(!memcmp(p1, p2, sizeof p1)); clear(); } while (0)
int main(void) {
    start(SCR_MAIN, RD(RD_OK, 1235, 2, MD_VDC, UN_V));
    const theme_t *t = &themes[0]; const fontset_t *f = &fontsets[0]; const dc_t d = {&u, &b1, t, f, 1000};
    clear();
    dr_right(&d, &f->m, 300, 50, "Abc", t->fg, t->bg); gfx_text(&b2, &f->m, 300 - gfx_text_w(&f->m, "Abc"), 50, "Abc", t->fg, t->bg); EQ();
    dr_mid(&d, &f->m, 160, 50, "Abc", t->fg, t->bg); gfx_text(&b2, &f->m, 160 - gfx_text_w(&f->m, "Abc") / 2, 50, "Abc", t->fg, t->bg); EQ();
    dr_disc(&d, 50, 50, 8, t->acc);
    assert(PX(p1, 50, 50) == t->acc && PX(p1, 50, 42) == t->acc && PX(p1, 58, 50) == t->acc && PX(p1, 42, 50) == t->acc && PX(p1, 50, 58) == t->acc);
    assert(PX(p1, 50, 41) == t->bg && PX(p1, 59, 50) == t->bg && PX(p1, 43, 43) == t->bg); clear();
    dr_battery(&d, 100, 100);
    assert(PX(p1, 100, 100) == t->dim && PX(p1, 120, 110) == t->dim && PX(p1, 101, 101) == t->bg && PX(p1, 102, 102) == t->dim);
    assert(PX(p1, 114, 108) == t->dim && PX(p1, 115, 105) == t->bg && PX(p1, 122, 103) == t->dim && PX(p1, 122, 107) == t->dim && PX(p1, 122, 102) == t->bg); clear();
    u.battery = 200; dr_battery(&d, 100, 100); assert(PX(p1, 118, 105) == t->dim && PX(p1, 119, 105) == t->bg); clear(); u.battery = 82;
    dr_value(&d, &f->xxl, 142, 306); // birim sağda, 8 px boşluk, sonra rakamlar
    int ux = 306 - gfx_text_w(&f->u, "V");
    gfx_text(&b2, &f->u, ux, 142, "V", t->acc, t->bg); gfx_text(&b2, &f->xxl, ux - 8 - gfx_text_w(&f->xxl, "12.35"), 142, "12.35", t->fg, t->bg); EQ();
    u.r.unit = UN_NONE; dr_value(&d, &f->xxl, 142, 306); gfx_text(&b2, &f->xxl, 306 - gfx_text_w(&f->xxl, "12.35"), 142, "12.35", t->fg, t->bg); EQ();
    for (int k = 0; k < 5; k++) { // 0 kademe oto, 1 elle, 2 tut, 3 mod oto, 4 AC + etkin değer
        u.r = RD(RD_OK, 1235, 2, k == 4 ? MD_VAC : MD_VDC, UN_V); u.r.autorange = k != 1; u.r.hold = k == 2; u.r.automode = k == 3;
        dr_head(&d, 14, 25, 14, t->bg);
        const char *ti = tr(0, k == 4 ? STR_MODE_VAC : STR_MODE_VDC), *st = tr(0, k == 1 ? STR_MANUAL : k == 2 ? STR_HOLD : k == 3 ? STR_MODE_AUTO : STR_AUTORANGE);
        int e = gfx_text(&b2, &f->m, 14, 25, ti, t->fg, t->bg);
        if (k == 4) gfx_text(&b2, &f->s, e + 8, 25, tr(0, STR_TRMS), t->dim, t->bg);
        gfx_text(&b2, &f->s, 272 - gfx_text_w(&f->s, st), 25, st, t->dim, t->bg);
        const dc_t d2 = {&u, &b2, t, f, 1000}; dr_battery(&d2, 284, 14); EQ();
    }
    u.have = false; dr_head(&d, 14, 25, 14, t->bg); // ölçüm yok: yalnızca seçilen mod ve pil
    gfx_text(&b2, &f->m, 14, 25, tr(0, STR_MODE_AUTO + u.r.mode), t->fg, t->bg); const dc_t d2 = {&u, &b2, t, f, 1000}; dr_battery(&d2, 284, 14); EQ();
    puts("test_s1 OK");
}
