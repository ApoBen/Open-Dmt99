// SPDX-License-Identifier: GPL-3.0-or-later
#include "../hw/link.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    // bit7 (stil): 1 biti koyar, 0 siler; diğer alanlar stilden etkilenmez
    for (int st = 0; st < 4; st++) for (int th = 0; th < 16; th++) for (int ah = 0; ah < 8; ah++) {
        uint8_t off = link_f2((uint8_t)st, (uint8_t)th, (uint8_t)ah, 0);
        uint8_t on = link_f2((uint8_t)st, (uint8_t)th, (uint8_t)ah, 1);
        assert((off & 0x80) == 0 && (on & 0x80) == 0x80);
        assert((on & 0x7F) == off);
    }
    // alan yerleşimi: st bit0-1, tema bit2-3 (theme>>2), Oto-Tut bit4-6
    assert(link_f2(3, 0, 0, 0) == 0x03);
    assert(link_f2(0, 4, 0, 0) == 0x04 && link_f2(0, 12, 0, 0) == 0x0C);
    assert(link_f2(0, 3, 0, 0) == 0x00);             // tema alt 2 biti bu bayta girmez
    assert(link_f2(0, 0, 1, 0) == 0x10 && link_f2(0, 0, 7, 0) == 0x70);
    assert(link_f2(0, 0, 8, 0) == 0x00);             // Oto-Tut 3 bit, 8 taşıp sıfırlanır
    assert(link_f2(0, 0, 0, 1) == 0x80);
    // tam örnek: st=2 -> 0x02, theme 13>>2=3 -> 3<<2=0x0C, ahold 5<<4=0x50, stil 1<<7=0x80; toplam 0xDE
    assert(link_f2(2, 13, 5, 1) == 0xDE);
    assert(link_f2(2, 13, 5, 0) == 0x5E);
    puts("test_link OK");
    return 0;
}
