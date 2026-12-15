// SPDX-License-Identifier: GPL-3.0-or-later
#include "../meter/cont.c"
#include <assert.h>
#include <stdio.h>
static reading_t r(int mode, rd_state_t st, int32_t v, int dec, int unit) { return (reading_t){.st = st, .value = v, .decimals = (uint8_t)dec, .mode = (uint8_t)mode, .unit = (uint8_t)unit}; }
#define F(m, st, v, d, u, t) (x = r(m, st, v, d, u), cont_feed(&c, &x, t))
int main(void) {
    cont_t c = {0}; reading_t x;
    assert(!cont_tick(&c, 5000));
    assert(F(MD_RES, RD_OK, 299, 1, UN_OHM, 5000)); // ilk paket hemen öter
    assert(F(MD_RES, RD_OK, 49, 0, UN_OHM, 5100) && F(MD_RES, RD_OK, 500, 1, UN_OHM, 5200)); // 30-50 arası korunur
    assert(!F(MD_RES, RD_OK, 501, 1, UN_OHM, 5300) && !F(MD_RES, RD_OK, 30, 0, UN_OHM, 5400));
    assert(F(MD_CONT, RD_OK, 0, 2, UN_OHM, 6000) && F(MD_CONT, RD_OL, 0, 0, UN_OHM, 6030) && cont_tick(&c, 6059) && !cont_tick(&c, 6060)); // en az 60 ms
    assert(F(MD_CONT, RD_OK, 1, 0, UN_OHM, 7000) && !F(MD_CONT, RD_OL, 0, 0, UN_OHM, 7100));
    assert(F(MD_CONT, RD_OK, 12, 3, UN_KOHM, 8000) && !F(MD_CONT, RD_OK, 51, 3, UN_KOHM, 8100) && !F(MD_CONT, RD_OK, 1, 0, UN_KOHM, 8200) && !F(MD_CONT, RD_OK, 1, 4, UN_MOHM, 8300));
    assert(F(MD_RES, RD_OK, 1, 0, UN_OHM, 9000) && cont_tick(&c, 9999) && !cont_tick(&c, 10000)); // 1000 ms paket yok
    assert(!F(MD_VDC, RD_OK, 1, 0, UN_V, 11000) && !F(MD_DIODE, RD_OK, 1, 0, UN_V, 11100) && !F(MD_RES, RD_NONE, 0, 0, UN_OHM, 11200) && !F(MD_RES, RD_BUSY, 0, 0, UN_OHM, 11300));
    c = (cont_t){0}; assert(F(MD_RES, RD_OK, 1, 0, UN_OHM, 4294967290u) && cont_tick(&c, 900) && !cont_tick(&c, 1100));
    c = (cont_t){0}; assert(F(MD_DIODE, RD_OK, 12, 3, UN_V, 100) && !F(MD_DIODE, RD_OK, 560, 3, UN_V, 300) && F(MD_DIODE, RD_OK, 29, 0, UN_MV, 400) && !F(MD_DIODE, RD_OL, 0, 0, UN_V, 500)); // diyot/süreklilik
    // 60 ms dolmadan high gelip ardından ara değer gelse bile 60 ms'de susmalı
    c = (cont_t){0}; assert(F(MD_RES, RD_OK, 5, 0, UN_OHM, 1000) && F(MD_RES, RD_OL, 0, 0, UN_OHM, 1020) && F(MD_RES, RD_OK, 40, 0, UN_OHM, 1040) && !cont_tick(&c, 1060));
    puts("test_cont OK");
}
