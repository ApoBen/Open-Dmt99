// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw.h"

// Büyük ölçüm: tek değer tam genişlikte, birim altında; alt satır kip durumunu gösterir.
void scr_big(const dc_t *d) {
    const theme_t *T = d->t;
    const fontset_t *F = d->f;
    const ui_t *u = d->u;
    char buf[12];
    const char *unit;
    uint16_t fg, ufg;
    if (dr_material(d)) dr_card(d, 6, 36, 308, 176, T->sf1);
    dr_head(d, 14, 25, 14, T->bg);
    dr_value_parts(d, buf, &unit, &fg, &ufg);
    dr_right(d, &F->big, 310, 170, buf, fg, T->bg);
    if (*unit) dr_right(d, &F->l, 310, 205, unit, ufg, T->bg);
    // Alt satır: dr_head ile aynı öncelik (HV, Oto-Tut, REL, HOLD)
    if (u->have) {
        bool hv = ui_hv(u, d->now);
        int id = hv ? STR_HV : u->ahold_st ? STR_AHOLD : u->rel_on ? STR_REL : u->r.hold ? STR_HOLD : -1;
        if (id >= 0 && dr_material(d)) dr_tag(d, &F->m, 160 - gfx_text_w(&F->m, S(id)) / 2, 232, S(id), hv);
        else if (id >= 0) dr_mid(d, &F->m, 160, 232, S(id), hv ? T->warn : T->acc, T->bg);
    }
}
