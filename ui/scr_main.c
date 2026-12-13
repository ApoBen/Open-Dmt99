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

void scr_main(const dc_t *d) {
    const theme_t *T = d->t;
    const fontset_t *F = d->f;
    const ui_t *u = d->u;
    char m[40], v[12];
    dr_head(d, 14, 25, 14, T->bg);
    dr_value(d, &F->xxl, 142, 306);
    int sec = ui_busy(u, d->now);
    if (sec >= 0) {
        busy_text(m, S(STR_MEASURING), sec > 999 ? 999 : sec);
        dr_mid(d, &F->m, 160, 170, m, T->acc, T->bg);
    }
    if (ui_short(u, d->now)) { // kısa devre şeridi
        gfx_rect(d->b, 0, 184, 320, 56, T->warn);
        dr_mid(d, &F->l, 160, 219, S(STR_SHORT), T->bg, T->warn);
        return;
    }
    gfx_rect(d->b, 14, 184, 292, 1, T->line);
    bool is_curr = u->r.mode == MD_ADC || u->r.mode == MD_AAC;
    int ids[3] = {STR_MIN, is_curr ? STR_MAH : STR_AVG, STR_MAX};
    for (int i = 0; i < 3; i++) {
        strcpy(v, "--");
        if (i == 1 && is_curr) {
            ui_charge_fmt(u, v);
        } else if (u->n) {
            int32_t s = i == 0 ? u->min4 : i == 1 ? (int32_t)(u->sum4 / (int64_t)u->n) : u->max4;
            ui_fmt4(s, u->r.decimals, v);
        }
        gfx_text(d->b, &F->s, 14 + 104 * i, 204, S(ids[i]), T->dim, T->bg);
        gfx_text(d->b, &F->m, 14 + 104 * i, 226, v, T->fg, T->bg);
    }
}
