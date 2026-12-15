// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw.h"

// Büyük ölçüm: tek değer tam genişlikte, birim altında; alt satır kip durumunu gösterir.
void scr_big(const dc_t *d) {
    const theme_t *T = d->t;
    const fontset_t *F = d->f;
    const ui_t *u = d->u;
    char buf[12];
    dr_head(d, 14, 25, 14, T->bg);
    // Renk kuralları dr_value ile aynı: kilitli soluk, HV uyarı rengi
    bool lat = ui_latched(u, d->now);
    bool hv = !lat && ui_hv(u, d->now);
    if (lat) ui_latched_fmt(u, buf);
    else ui_value(u, d->now, buf);
    const char *unit = lat ? ui_unit(u->cap_hold.unit) : u->ahold_st == 2 ? ui_unit(u->ahold_val.unit) : (u->have ? ui_unit(u->r.unit) : "");
    uint16_t fg = lat ? T->dim : hv ? T->warn : T->fg;
    uint16_t ufg = lat ? T->dim : hv ? T->warn : T->acc;
    dr_right(d, &F->big, 310, 170, buf, fg, T->bg);
    if (*unit) dr_right(d, &F->l, 310, 205, unit, ufg, T->bg);
    // Alt satır: dr_head ile aynı öncelik (HV, Oto-Tut, REL, HOLD)
    if (u->have) {
        int id = hv ? STR_HV : u->ahold_st ? STR_AHOLD : u->rel_on ? STR_REL : u->r.hold ? STR_HOLD : -1;
        if (id >= 0) dr_mid(d, &F->m, 160, 232, S(id), hv ? T->warn : T->acc, T->bg);
    }
}
