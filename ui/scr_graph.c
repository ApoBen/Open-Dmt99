// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw.h"
#include <string.h>

// "<metin>  <sn> s" (sn en çok 999)
static void busy_text(char *o, const char *s, int sec) {
    size_t n = strlen(s);
    if (n > 20) n = 20;
    memcpy(o, s, n);
    o[n++] = ' ';
    o[n++] = ' ';
    if (sec > 99) o[n++] = (char)('0' + sec / 100);
    if (sec > 9) o[n++] = (char)('0' + sec / 10 % 10);
    o[n++] = (char)('0' + sec % 10);
    o[n++] = ' ';
    o[n++] = 's';
    o[n] = 0;
}

void scr_graph(const dc_t *d) {
    const theme_t *T = d->t;
    const fontset_t *F = d->f;
    const ui_t *u = d->u;
    band_t *b = d->b;
    char m[40], v[12];
    bool mat = dr_material(d);
    if (mat) { // Material: üst şerit, grafik ve istatistik kartları
        dr_card(d, 2, 2, 316, 26, T->sf1);
        dr_card(d, 6, 128, 224, 104, T->sf1);
        dr_card(d, 230, 128, 88, 104, T->sf2);
    } else {
        gfx_rect(b, 0, 0, 320, 29, T->pan);
    }
    dr_head(d, 12, 21, 9, T->pan);
    dr_value(d, &F->xl, 98, 306);
    int sec = ui_busy(u, d->now);
    if (sec >= 0) {
        busy_text(m, S(STR_MEASURING), sec > 999 ? 999 : sec);
        dr_right(d, &F->s, 306, 118, m, T->acc, T->bg);
    }
    gfx_rect(b, 0, 122, 320, 1, T->line);
    gfx_text(b, &F->s, 12, 141, S(STR_LAST60), T->dim, T->bg);
    for (int y = 150; y <= 202; y += 26) gfx_rect(b, 12, y, 210, 1, T->line);
    int n = u->nhist > UI_HIST ? UI_HIST : u->nhist, px[UI_HIST], py[UI_HIST];
    int32_t lo = n ? u->hist[0] : 0, hi = lo;
    for (int i = 1; i < n; i++) {
        if (u->hist[i] < lo) lo = u->hist[i];
        if (u->hist[i] > hi) hi = u->hist[i];
    }
    for (int i = 0; i < n; i++) { // örnek konumları
        px[i] = 12 + (60 - n + i) * 209 / 59;
        py[i] = hi == lo ? 176 : 202 - (int)(((int64_t)u->hist[i] - lo) * 52 / ((int64_t)hi - lo));
    }
    if (n == 1) gfx_rect(b, px[0], py[0], 2, 2, T->acc);
    for (int i = 1; i < n; i++) { // çizgi ve bir piksel aşağısı
        gfx_line(b, px[i - 1], py[i - 1], px[i], py[i], T->acc);
        gfx_line(b, px[i - 1], py[i - 1] + 1 > 203 ? 203 : py[i - 1] + 1, px[i], py[i] + 1 > 203 ? 203 : py[i] + 1, T->acc);
    }
    static const int ids[3] = {STR_MAX, STR_AVG, STR_MIN};
    for (int i = 0; i < 3; i++) {
        int32_t s = i == 0 ? u->max4 : i == 1 ? (u->n ? (int32_t)(u->sum4 / (int64_t)u->n) : 0) : u->min4;
        strcpy(v, "--");
        if (u->n) ui_fmt4(s, u->r.decimals, v);
        gfx_text(b, &F->s, 236, 141 + 35 * i, S(ids[i]), T->dim, T->bg);
        gfx_text(b, &F->m, 236, 159 + 35 * i, v, T->fg, T->bg);
    }
}
