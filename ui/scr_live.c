// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw.h"
#include <string.h>

void scr_live(const dc_t *d) {
    const theme_t *T = d->t;
    const fontset_t *F = d->f;
    band_t *b = d->b;
    char v[12];
    if (dr_material(d)) dr_card(d, 12, 40, 296, 190, T->sf1);
    dr_head(d, 14, 25, 14, T->bg);
    ui_value(d->u, d->now, v);
    bool stale = !strcmp(v, "----");
    bool live = !stale && d->u->r.st == RD_OK && d->u->r.value > 0;
    if (live) dr_mid(d, &F->l, 160, 82, S(STR_LIVE_ON), T->warn, T->bg);
    else if (stale) dr_mid(d, &F->l, 160, 82, "----", T->dim, T->bg);
    else dr_mid(d, &F->m, 160, 82, S(STR_LIVE_OFF), T->dim, T->bg);
    gfx_rect(b, 40, 108, 170, 20, T->dim); // kablo
    gfx_rect(b, 210, 114, 50, 8, live ? T->warn : T->dim);
    if (live) {
        gfx_line(b, 270, 118, 286, 118, T->warn);
        gfx_line(b, 268, 108, 282, 98, T->warn);
        gfx_line(b, 268, 128, 282, 138, T->warn);
    }
    static const int jx[3] = {26, 26, 58}, jy[3] = {186, 214, 214};
    uint16_t hole = dr_material(d) ? T->sf1 : T->bg; // Material'de halka içi kartın rengi
    for (int i = 0; i < 3; i++) { // boş girişler: halka
        dr_disc(d, jx[i], jy[i], 8, T->dim);
        dr_disc(d, jx[i], jy[i], 6, hole);
    }
    dr_disc(d, 58, 186, 8, T->acc); // V girişi dolu
    gfx_text(b, &F->s, 72, 190, "V", T->acc, T->bg);
}
