// SPDX-License-Identifier: GPL-3.0-or-later
#include "../meter/smart.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static smart_t s; static reading_t o;
static bool f(int mode, rd_state_t st, int32_t v, int dec, int unit, bool am, uint32_t t) {
    reading_t x; memset(&x, 0, sizeof x); x.st = st; x.value = v; x.decimals = (uint8_t)dec; x.mode = (uint8_t)mode; x.unit = (uint8_t)unit; x.automode = am;
    memset(&o, 0xEE, sizeof o); bool b = smart_feed(&s, &x, t, &o); if (b) assert(o.st == st && o.value == v && o.decimals == dec && o.mode == mode && o.unit == unit && o.automode == am); return b;
}
int main(void) {
    assert(f(MD_RES, RD_OK, 100, 0, UN_OHM, true, 1000) && !s.doubtful);                       // ilk paket geçer
    assert(f(MD_RES, RD_OK, 119, 0, UN_OHM, true, 1200) && !s.doubtful);
    assert(!f(MD_CAP, RD_OK, 10, 0, UN_NF, true, 1400) && f(MD_CAP, RD_OK, 10, 0, UN_NF, true, 1600)); // ikinci pakette kabul
    assert(f(MD_CAP, RD_BUSY, 0, 0, UN_NONE, true, 1800) && !f(MD_CAP, RD_NONE, 0, 0, UN_NONE, true, 1900));
    assert(!f(MD_FREQ, RD_OK, 5, 0, UN_HZ, true, 2000) && !f(MD_TEMP, RD_OK, 5, 0, UN_C, true, 2100) && !f(MD_FREQ, RD_OK, 5, 0, UN_HZ, true, 2200)); // aday değişirse baştan
    assert(f(MD_CAP, RD_OK, 10, 0, UN_NF, true, 2300) && !f(MD_FREQ, RD_OK, 5, 0, UN_HZ, true, 2400)); // eski mod adayı siler
    assert(f(MD_VDC, RD_OK, -101, 2, UN_V, true, 2600) && f(MD_VAC, RD_OK, 2300, 1, UN_V, true, 2700) && f(MD_VDC, RD_OK, 1001, 0, UN_MV, true, 2800)); // 1 V üstü beklemez
    assert(f(MD_VAC, RD_OL, 0, 0, UN_V, true, 2900));                                          // OL gerilim de beklemez
    memset(&s, 0, sizeof s); assert(f(MD_RES, RD_OK, 1, 0, UN_KOHM, true, 100) && !f(MD_VDC, RD_OK, 100, 2, UN_V, true, 200)); // tam 1 V bekler
    // bilinen kusur: gerilim ile direnç arasında gidip gelme
    assert(!s.doubtful && f(MD_RES, RD_OK, 1, 0, UN_KOHM, true, 300) && s.doubtful && f(MD_RES, RD_OK, 1, 0, UN_KOHM, true, 2299) && s.doubtful && f(MD_RES, RD_OK, 1, 0, UN_KOHM, true, 2300) && !s.doubtful);
    assert(!f(MD_VDC, RD_OK, 100, 0, UN_MV, true, 5000) && f(MD_VDC, RD_OK, 100, 0, UN_MV, true, 5100) && !s.doubtful); // tek yönlü geçiş şüpheli değil
    assert(!f(MD_RES, RD_OK, 1, 0, UN_KOHM, true, 7001) && !s.doubtful);                       // 2 s'den eski
    // direnç sıçraması: %20'den fazla
    memset(&s, 0, sizeof s); assert(f(MD_RES, RD_OK, 1000, 0, UN_OHM, true, 100) && f(MD_RES, RD_OK, 12, 1, UN_KOHM, true, 200) && !s.doubtful && f(MD_RES, RD_OK, 15, 1, UN_KOHM, true, 300) && s.doubtful);
    memset(&s, 0, sizeof s); assert(f(MD_RES, RD_OK, 1000, 0, UN_OHM, true, 100) && f(MD_RES, RD_OK, 799, 0, UN_OHM, true, 200) && s.doubtful);
    memset(&s, 0, sizeof s); assert(f(MD_RES, RD_OK, 99999, 0, UN_MOHM, true, 100) && f(MD_RES, RD_OL, 0, 0, UN_MOHM, true, 200) && f(MD_RES, RD_OK, 5, 0, UN_OHM, true, 300) && !s.doubtful); // OL araya girerse karşılaştırma yok
    // tek prob 50 Hz AC kuplaj gürültüsü (<= 5 V) yoksayılır; 20 V'tan 1.3 V'a düşünce boşta (RD_NONE) durumuna döner
    memset(&s, 0, sizeof s);
    assert(f(MD_RES, RD_OK, 1, 0, UN_KOHM, true, 100) && !f(MD_VAC, RD_OK, 390, 2, UN_V, true, 200) && !f(MD_VAC, RD_OK, 390, 2, UN_V, true, 300));
    assert(f(MD_VAC, RD_OK, 200, 1, UN_V, true, 400));
    { reading_t x = {.st = RD_OK, .value = 130, .decimals = 2, .mode = MD_VAC, .unit = UN_V, .automode = true};
      assert(smart_feed(&s, &x, 500, &o) && o.st == RD_NONE && o.mode == MD_AUTO && o.automode); }
    // elle seçilen mod hiç beklemez
    memset(&s, 0, sizeof s); assert(f(MD_RES, RD_OK, 5, 0, UN_OHM, false, 100) && f(MD_VDC, RD_OK, 1, 1, UN_V, false, 200) && f(MD_RES, RD_OK, 500, 0, UN_OHM, false, 300) && !s.doubtful);
    puts("test_smart OK");
}
