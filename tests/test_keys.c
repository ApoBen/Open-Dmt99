// SPDX-License-Identifier: GPL-3.0-or-later
#include "hw_test.h"
#include "../hw/keys.c"
int main(void) {
    R(PC + CFGLR) = R(PC + CFGHR) = 0x44444444; keys_init();
    assert(R(RCC_APB2) & 0x10); for (int i = 8; i <= 12; i++) assert(mode(PC, i) == M_PULL && (R(PC + OUTDR) >> i & 1));
    assert(mode(PC, 2) == M_PULL && (R(PC + OUTDR) & 4) && mode(PC, 1) == 4 && mode(PC, 13) == 4);
    R(PC + INDR) = 0xFFFF; assert(keys_raw() == 0); R(PC + INDR) = 0xFFFF & ~(1u << 8 | 1u << 12 | 4); assert(keys_raw() == (1 | 16 | 32));
    keys_t k = {0}; assert(keys_step(&k, 0, 1000) == 0 && keys_held(&k, 1000) == 0);
    assert(keys_step(&k, 1, 1001) == 0 && keys_step(&k, 0, 1005) == 0 && keys_step(&k, 1, 1010) == 0 && keys_step(&k, 1, 1029) == 0 && keys_held(&k, 1029) == 0); // sıçrama
    assert(keys_step(&k, 1, 1030) == 1 && keys_step(&k, 1, 1031) == 0 && keys_held(&k, 1530) == 500);
    assert(keys_step(&k, 3, 1600) == 0 && keys_step(&k, 3, 1620) == 2 && keys_held(&k, 1720) == 100); // ikinci tuş
    assert(keys_step(&k, 0, 2000) == 0 && keys_step(&k, 0, 2020) == 0 && keys_held(&k, 2020) == 0);
    k = (keys_t){0}; assert(keys_step(&k, 4, 4294967290u) == 0 && keys_step(&k, 4, 13) == 0 && keys_step(&k, 4, 14) == 4 && keys_held(&k, 114) == 100); // sayaç taşması
    puts("test_keys OK");
}
