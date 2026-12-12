// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw_test.h"
int main(void) {
    const theme_t *t = &themes[0];
    for (int live = 0; live < 2; live++) {
        start(SCR_MAIN, RD(RD_OK, live, 0, MD_LIVE, UN_NONE)); assert(same(shot(24), shot(240)));
        uint16_t *a = shot(24); // yalnızca V girişi dolu
        assert(PX(a, 58, 186) == t->acc && PX(a, 26, 186) == t->bg && PX(a, 26, 214) == t->bg && PX(a, 58, 214) == t->bg);
        assert(PX(a, 26, 179) == t->dim && PX(a, 100, 118) == t->dim && PX(a, 230, 118) == (live ? t->warn : t->dim) && PX(a, 278, 118) == (live ? t->warn : t->bg));
        free(a); assert((count(t->warn) > 0) == live);
    }
    uint16_t *a = shot(24); u.t_rd = 1000u - 5000u; assert(!same(a, shot(24))); assert(count(t->warn) == 0); // bayat veri: canlı denmez
    puts("test_s3 OK");
}
