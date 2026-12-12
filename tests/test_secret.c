// SPDX-License-Identifier: GPL-3.0-or-later
#include "../ui/secret.c"
#include <assert.h>
#include <stdio.h>
static const int K[9] = {KEY_UP, KEY_UP, KEY_DOWN, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_LEFT, KEY_RIGHT, KEY_OK};
int main(void) {
    secret_t s = {0}; uint32_t t = 4294966000u; // sayaç taşması
    for (int tur = 0; tur < 2; tur++) for (int i = 0; i < 9; i++) assert(secret_step(&s, K[i], t += 1500) == (i == 8));
    for (int i = 0; i < 9; i++) assert(!secret_step(&s, K[i], t += i == 4 ? 1501 : 100)); // geç kaldı
    s = (secret_t){0}; assert(!secret_step(&s, KEY_UP, t += 100)); // fazladan yukarı: son ikisi sayılır
    for (int i = 0; i < 9; i++) assert(secret_step(&s, K[i], t += 100) == (i == 8));
    assert(!secret_step(&s, KEY_UP, t)); assert(!secret_step(&s, KEY_DOWN, t)); // yanlış tuş
    for (int i = 0; i < 9; i++) assert(secret_step(&s, K[i], t += 100) == (i == 8));
    for (int i = 0; i < 4; i++) secret_step(&s, K[i], t += 100);
    assert(!secret_step(&s, KEY_UP, t += 100)); // yanlış ama ilk tuş olabilir
    for (int i = 1; i < 9; i++) assert(secret_step(&s, K[i], t += 100) == (i == 8));
    puts("test_secret OK");
}
