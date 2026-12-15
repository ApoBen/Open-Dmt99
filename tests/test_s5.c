// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw_test.h"
int main(void) {
    const theme_t *t = &themes[0];
    start(SCR_MENU, RD(RD_OK, 1235, 2, MD_VDC, UN_V)); assert(same(shot(24), shot(240)));
    for (int i = 0; i < MI_N; i++) {
        u.sel = (uint8_t)i;
        int vis = i < 9 ? i : 8;
        uint16_t *a = shot(24);
        assert(PX(a, 0, 34 + vis * 22) == t->acc && PX(a, 313, 55 + vis * 22) == t->pan && PX(a, 313, 33 + vis * 22) == t->bg);
        free(a);
    }
    u.sel = 0;
    ui_t k = u; uint16_t *a; // her ayar ekranda görünür
#define CHG(field, v) a = shot(24); u.set.field = v; assert(!same(a, shot(24))); u = k
    CHG(lang, 1); CHG(theme, 1); CHG(style, 1); CHG(font, 1); CHG(brightness, 40); CHG(off_min, 0); CHG(off_min, 30); CHG(start_last, 0); CHG(splash, 1); CHG(buzzer, 0);
    u.sel = MI_VIEW; k = u; CHG(view, 1); // satır 9'dan sonra kaydırmalı, seçili olmalı
    u.sel = MI_INFO; k = u;
    CHG(wifi_en, 0); CHG(ble_en, 0);
    u.screen = SCR_CHARGE; assert(same(shot(24), shot(240)));
    a = shot(24); assert(PX(a, 60, 144) == t->acc && PX(a, 223, 149) == t->acc && PX(a, 224, 149) == t->pan && PX(a, 259, 144) == t->pan && PX(a, 260, 144) == t->bg && PX(a, 100, 150) == t->bg);
    u.r.value = 4321; u.r.mode = MD_LIVE; u.have = false; assert(same(a, shot(24))); // ölçümden bağımsız
    a = shot(24); u.battery = 50; assert(!same(a, shot(24)));
    u.screen = SCR_INFO; assert(same(shot(24), shot(240)));
    a = shot(24); u.battery = 82; assert(!same(a, shot(24)));
    a = shot(24); u.set.lang = 1; assert(!same(a, shot(24)));
    puts("test_s5 OK");
}
