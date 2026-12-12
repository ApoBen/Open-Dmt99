// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw_test.h"
int main(void) {
    const theme_t *t = &themes[0];
    start(SCR_GRAPH, RD(RD_OK, 1235, 2, MD_VDC, UN_V)); assert(same(shot(24), shot(240)));
    uint16_t *a = shot(24); assert(PX(a, 0, 0) == t->pan && PX(a, 319, 28) == t->pan && PX(a, 0, 29) == t->bg && PX(a, 0, 122) == t->line && PX(a, 12, 150) == t->line && PX(a, 12, 202) == t->line); free(a);
    u.nhist = 60; for (int i = 0; i < 60; i++) u.hist[i] = 5; // sabit değer ortada
    a = shot(24); assert(PX(a, 100, 176) == t->acc && PX(a, 221, 176) == t->acc && PX(a, 12, 176) == t->acc && PX(a, 224, 176) == t->bg); free(a);
    for (int i = 0; i < 60; i++) u.hist[i] = i & 1 ? 99990000 : -99990000; // uç değerler taşmaz
    a = shot(24); for (int y = 124; y < 149; y++) for (int x = 60; x < 230; x++) assert(PX(a, x, y) != t->acc);
    for (int x = 0; x < 230; x++) for (int y = 204; y < 240; y++) assert(PX(a, x, y) != t->acc);
    free(a);
    for (int i = 0; i < 60; i++) u.hist[i] = i; // artan değer: sol altta başlar, sağ üstte biter
    a = shot(24); assert(PX(a, 12, 202) == t->acc && PX(a, 221, 150) == t->acc); free(a);
    u.nhist = 1; free(shot(24)); u.nhist = 0; free(shot(24)); u.n = 0; free(shot(24));
    start(SCR_GRAPH, RD(RD_BUSY, 0, 0, MD_CAP, UN_UF)); a = shot(24); u.t_busy = 900u - 3000u; assert(!same(a, shot(24)));
    puts("test_s4 OK");
}
