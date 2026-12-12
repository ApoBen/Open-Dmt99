// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw_test.h"
int main(void) {
    start(SCR_MAIN, RD(RD_OK, 1235, 2, MD_VDC, UN_V)); assert(same(shot(24), shot(240)));
    uint16_t *a = shot(24); assert(PX(a, 14, 184) == themes[0].line && PX(a, 305, 184) == themes[0].line && PX(a, 306, 184) == themes[0].bg); free(a);
    ui_t k = u; a = shot(24); u.min4 -= 10000; assert(!same(a, shot(24))); u = k;
    a = shot(24); u.max4 += 10000; assert(!same(a, shot(24))); u = k; a = shot(24); u.sum4 += 10000; assert(!same(a, shot(24))); u = k;
    u.n = 0; free(shot(24)); // sıfıra bölme yok
    settings_default(&s); ui_init(&u, &s); free(shot(24)); // hiç ölçüm yok
    start(SCR_MAIN, RD(RD_OK, 2, 3, MD_DIODE, UN_V)); assert(count(themes[0].warn) > 14000); // kısa devre şeridi
    start(SCR_MAIN, RD(RD_OK, 612, 3, MD_DIODE, UN_V)); assert(count(themes[0].warn) == 0);
    start(SCR_MAIN, RD(RD_OK, -9999, 1, MD_VDC, UN_MV)); a = shot(24); // en geniş değer kenara değmez
    for (int y = 60; y < 170; y++) for (int x = 0; x < 6; x++) assert(PX(a, x, y) == themes[0].bg && PX(a, 319 - x, y) == themes[0].bg);
    free(a);
    start(SCR_MAIN, RD(RD_BUSY, 0, 0, MD_CAP, UN_UF)); a = shot(24); u.t_busy = 900u - 3000u; assert(!same(a, shot(24))); // saniye ilerler
    puts("test_s2 OK");
}
