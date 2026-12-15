// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw.h"

void dr_right(const dc_t *d, const font_t *f, int right, int base, const char *s, uint16_t fg, uint16_t bg) {
    gfx_text(d->b, f, right - gfx_text_w(f, s), base, s, fg, bg);
}

void dr_mid(const dc_t *d, const font_t *f, int cx, int base, const char *s, uint16_t fg, uint16_t bg) {
    gfx_text(d->b, f, cx - gfx_text_w(f, s) / 2, base, s, fg, bg);
}

void dr_battery(const dc_t *d, int x, int y) {
    uint16_t c = d->t->dim;
    int p = d->u->battery > 100 ? 100 : d->u->battery;
    gfx_rect(d->b, x, y, 21, 1, c);       // üst
    gfx_rect(d->b, x, y + 10, 21, 1, c);  // alt
    gfx_rect(d->b, x, y, 1, 11, c);       // sol
    gfx_rect(d->b, x + 20, y, 1, 11, c);  // sağ
    gfx_rect(d->b, x + 21, y + 3, 2, 5, c); // uç
    gfx_rect(d->b, x + 2, y + 2, 17 * p / 100, 7, c);
}

void dr_disc(const dc_t *d, int cx, int cy, int r, uint16_t c) {
    for (int dy = -r; dy <= r; dy++) {
        int w = 0;
        while ((w + 1) * (w + 1) + dy * dy <= r * r) w++;
        gfx_rect(d->b, cx - w, cy + dy, 2 * w + 1, 1, c);
    }
}

void dr_value_parts(const dc_t *d, char buf[12], const char **unit, uint16_t *fg, uint16_t *ufg) {
    bool lat = ui_latched(d->u, d->now);
    bool hv = !lat && ui_hv(d->u, d->now);
    if (lat) ui_latched_fmt(d->u, buf);
    else ui_value(d->u, d->now, buf);
    *unit = lat ? ui_unit(d->u->cap_hold.unit) : d->u->ahold_st == 2 ? ui_unit(d->u->ahold_val.unit) : (d->u->have ? ui_unit(d->u->r.unit) : "");
    *fg = lat ? d->t->dim : hv ? d->t->warn : d->t->fg;
    *ufg = lat ? d->t->dim : hv ? d->t->warn : d->t->acc;
}

void dr_value(const dc_t *d, const font_t *f, int base, int right) {
    char buf[12];
    const char *unit;
    uint16_t fg, ufg;
    dr_value_parts(d, buf, &unit, &fg, &ufg);
    if (*unit) {
        dr_right(d, &d->f->u, right, base, unit, ufg, d->t->bg);
        right -= gfx_text_w(&d->f->u, unit) + 8;
    }
    dr_right(d, f, right, base, buf, fg, d->t->bg);
}

void dr_head(const dc_t *d, int x, int base, int bat_y, uint16_t bg) {
    const reading_t *r = &d->u->r;
    bool have = d->u->have;
    int e = gfx_text(d->b, &d->f->m, x, base, S(STR_MODE_AUTO + r->mode), d->t->fg, bg);
    if (have) {
        if (r->mode == MD_VAC || r->mode == MD_AAC) gfx_text(d->b, &d->f->s, e + 8, base, S(STR_TRMS), d->t->dim, bg);
        bool hv = ui_hv(d->u, d->now);
        int id = hv ? STR_HV : d->u->ahold_st ? STR_AHOLD : d->u->rel_on ? STR_REL : r->hold ? STR_HOLD : r->automode ? STR_MODE_AUTO : r->autorange ? STR_AUTORANGE : STR_MANUAL;
        uint16_t stc = hv ? d->t->warn : (d->u->ahold_st || d->u->rel_on) ? d->t->acc : d->t->dim;
        dr_right(d, &d->f->s, 272, base, S(id), stc, bg);
    }
    dr_battery(d, 284, bat_y);
}
