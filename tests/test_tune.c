// SPDX-License-Identifier: GPL-3.0-or-later
#include "../game/tune.c"
#include <assert.h>
#include <stdio.h>
int main(void) {
    static const note_t a[] = {{440, 100}, {440, 100}, {0, 50}, {880, 100}}; tune_t t; uint32_t b = 4294967200u;
    tune_start(&t, a, 4, false);
    assert(tune_step(&t, b) == 440 && tune_step(&t, b + 89) == 440 && tune_step(&t, b + 90) == 0 && tune_step(&t, b + 99) == 0); // aynı nota arası 10 ms
    assert(tune_step(&t, b + 100) == 440 && tune_step(&t, b + 199) == 440 && tune_step(&t, b + 200) == 0 && tune_step(&t, b + 250) == 880);
    assert(tune_step(&t, b + 349) == 880 && tune_step(&t, b + 350) == 0 && tune_step(&t, b + 99999) == 0);
    tune_start(&t, a, 4, true); assert(tune_step(&t, 1000) == 440 && tune_step(&t, 1260) == 880 && tune_step(&t, 1350) == 440 && tune_step(&t, 1350 + 350 * 3 + 260) == 880);
    static const note_t tek[] = {{500, 100}}; tune_start(&t, tek, 1, true); assert(tune_step(&t, 0) == 500 && tune_step(&t, 95) == 0 && tune_step(&t, 100) == 500);
    static const note_t sifir[] = {{300, 0}, {400, 0}}; tune_start(&t, sifir, 2, true); assert(tune_step(&t, 0) == 0 && tune_step(&t, 10) == 0); // sonsuz döngü yok
    tune_start(&t, a, 0, true); assert(tune_step(&t, 5) == 0);
    puts("test_tune OK");
}
