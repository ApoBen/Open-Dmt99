// SPDX-License-Identifier: GPL-3.0-or-later
#include "secret.h"

static const int SEQ[9] = {
    KEY_UP, KEY_UP, KEY_DOWN, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_LEFT, KEY_RIGHT, KEY_OK};

// test secret.c'yi include ederken Makefile da bağlar: çakışmasın diye zayıf
#if defined(__GNUC__)
__attribute__((weak))
#endif
bool secret_step(secret_t *s, int key, uint32_t now_ms) {
    if (s->pos && now_ms - s->t > 1500) s->pos = 0; // zaman aşımı; sarmaya dayanıklı fark
    if (key == SEQ[s->pos]) {
        s->t = now_ms;
        if (s->pos == 8) { s->pos = 0; return true; }
        s->pos++;
        return false;
    }
    s->t = now_ms;
    // yanlış tuş: son UP(lar) yeni diziyi başlatabilir
    s->pos = key == KEY_UP ? (s->pos == 2 ? 2 : 1) : 0;
    return false;
}