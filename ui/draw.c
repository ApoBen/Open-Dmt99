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

// Tamsayı karekök (en büyük r, r*r <= n)
static int isqrt_i(int n) {
    int r = 0;
    while ((r + 1) * (r + 1) <= n) r++;
    return r;
}

// r yarıçaplı köşede satır i'nin soldan boş kalan piksel sayısı (satır merkezi, 2x ölçekli tamsayı)
static int corner_inset(int r, int i) {
    int dy = 2 * r - 2 * i - 1;
    return (2 * r - isqrt_i(4 * r * r - dy * dy)) / 2;
}

// Köşeleri r yarıçaplı dolgu. Yalnızca bu bantla kesişen satırlar çizilir; şekil dışı piksel dokunulmaz.
static void rrect(const dc_t *d, int x, int y, int w, int h, int r, uint16_t c) {
    if (w <= 0 || h <= 0) return;
    if (r > h / 2) r = h / 2;
    if (r > w / 2) r = w / 2;
    int i0 = d->b->y0 - y < 0 ? 0 : d->b->y0 - y;
    int i1 = d->b->y0 + d->b->h - y > h ? h : d->b->y0 + d->b->h - y;
    for (int i = i0; i < i1; i++) {
        int in = i < r ? corner_inset(r, i) : i >= h - r ? corner_inset(r, h - 1 - i) : 0;
        gfx_rect(d->b, x + in, y + i, w - 2 * in, 1, c);
    }
}

bool dr_material(const dc_t *d) { return d->u->set.style == STYLE_MATERIAL; }

void dr_card(const dc_t *d, int x, int y, int w, int h, uint16_t c) { rrect(d, x, y, w, h, 10, c); }

void dr_pill(const dc_t *d, int x, int y, int w, int h, uint16_t c) { rrect(d, x, y, w, h, h / 2, c); }

// Etiket: metnin 8 px solunda ve sağında hap; x metnin sol kenarı, base taban çizgisi
void dr_tag(const dc_t *d, const font_t *f, int x, int base, const char *s, bool alert) {
    dr_pill(d, x - 8, base - 15, gfx_text_w(f, s) + 16, 20, alert ? d->t->warn : d->t->sf3);
    gfx_text(d->b, f, x, base, s, alert ? d->t->bg : d->t->acc, d->t->bg);
}

void dr_head(const dc_t *d, int x, int base, int bat_y, uint16_t bg) {
    const reading_t *r = &d->u->r;
    bool have = d->u->have;
    bool mat = dr_material(d);
    const char *mode = S(STR_MODE_AUTO + r->mode);
    int e;
    if (mat) {
        dr_tag(d, &d->f->m, x, base, mode, false);
        e = x + gfx_text_w(&d->f->m, mode) + 8; // hap sonu
    } else {
        e = gfx_text(d->b, &d->f->m, x, base, mode, d->t->fg, bg);
    }
    if (have) {
        if (r->mode == MD_VAC || r->mode == MD_AAC) {
            if (mat) dr_tag(d, &d->f->s, e + 16, base, S(STR_TRMS), false);
            else gfx_text(d->b, &d->f->s, e + 8, base, S(STR_TRMS), d->t->dim, bg);
        }
        bool hv = ui_hv(d->u, d->now);
        int id = hv ? STR_HV : d->u->ahold_st ? STR_AHOLD : d->u->rel_on ? STR_REL : r->hold ? STR_HOLD : r->automode ? STR_MODE_AUTO : r->autorange ? STR_AUTORANGE : STR_MANUAL;
        if (mat) dr_tag(d, &d->f->s, 264 - gfx_text_w(&d->f->s, S(id)), base, S(id), hv);
        else {
            uint16_t stc = hv ? d->t->warn : (d->u->ahold_st || d->u->rel_on) ? d->t->acc : d->t->dim;
            dr_right(d, &d->f->s, 272, base, S(id), stc, bg);
        }
    }
    dr_battery(d, 284, bat_y);
}
