// SPDX-License-Identifier: GPL-3.0-or-later
#include "tune.h"

void tune_start(tune_t *t, const note_t *notes, int n, bool loop) {
    t->notes = notes; t->n = n; t->i = 0; t->loop = loop; t->started = false;
}

uint16_t tune_step(tune_t *t, uint32_t now_ms) {
    if (t->n <= 0) return 0;
    uint32_t toplam = 0;
    for (int k = 0; k < t->n; k++) toplam += t->notes[k].ms;
    if (toplam == 0) return 0; // hepsi 0 ms ise donguye girme
    if (!t->started) {
        t->t = now_ms;
        t->started = true;
    }
    if (!t->loop && t->i >= t->n) return 0; // bitti
    while (t->notes[t->i].ms != 0 && now_ms - t->t >= t->notes[t->i].ms) {
        t->t += t->notes[t->i].ms;
        if (++t->i >= t->n) {
            if (!t->loop) {
                t->i = t->n - 1; // bitti, son notada kal; ses yok
                return 0;
            }
            t->i = 0;
        }
    }
    const note_t *n0 = &t->notes[t->i];
    const note_t *nx = &t->notes[t->i + 1 < t->n ? t->i + 1 : 0];
    // Ayni hz arka arkayken notalar arasini kesmemek icin son 10 ms sessiz
    if (n0->ms > 10 && nx->hz == n0->hz && n0->ms - (now_ms - t->t) <= 10) return 0;
    return n0->hz;
}