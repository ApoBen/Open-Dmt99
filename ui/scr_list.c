// SPDX-License-Identifier: GPL-3.0-or-later
// B: Mod listeli ana ekran (sol kenar çubuğunda mod listesi, sağda değer ve Min/Maks)
#include "draw.h"
#include <string.h>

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

static uint8_t norm_mode(uint8_t m) {
    if (m == MD_DUTY) return MD_FREQ;
    return m;
}

void scr_list(const dc_t *d) {
    const theme_t *T = d->t;
    const fontset_t *F = d->f;
    const ui_t *u = d->u;
    static const uint8_t modes[12] = {
        MD_VDC, MD_VAC, MD_RES, MD_DIODE, MD_CONT, MD_CAP, MD_FREQ,
        MD_ADC, MD_AAC, MD_NCV, MD_LIVE, MD_TEMP
    };
    static const int labels[12] = {
        STR_SL_VDC, STR_SL_VAC, STR_SL_RES, STR_SL_DIODE, STR_SL_CONT, STR_SL_CAP, STR_SL_FREQ,
        STR_SL_ADC, STR_SL_AAC, STR_SL_NCV, STR_SL_LIVE, STR_SL_TEMP
    };
    const int side_w = 84;
    const int row_h = 40;
    bool mat = dr_material(d);
    if (mat) { // Material: yan panel, değer alanı ve alt istatistik kartları
        dr_card(d, 4, 4, side_w - 8, LCD_H - 8, T->sf1);
        dr_card(d, side_w + 8, 34, LCD_W - side_w - 16, 144, T->sf1);
        dr_card(d, side_w + 8, 186, LCD_W - side_w - 16, 50, T->sf2);
    } else {
        gfx_rect(d->b, 0, 0, side_w, LCD_H, T->pan);
    }

    uint8_t cur = norm_mode(u->r.mode);
    int idx = -1;
    for (int i = 0; i < 12; i++) if (modes[i] == cur) { idx = i; break; }
    int start = 0;
    if (idx >= 6) {
        start = idx - 2;
        if (start > 12 - 6) start = 12 - 6;
    }
    for (int r = 0; r < 6; r++) {
        int mi = start + r;
        bool act = mi == idx;
        int top = r * row_h;
        uint16_t bg = act ? T->acc : T->pan;
        uint16_t fg = act ? T->bg : T->dim;
        if (act) {
            if (mat) dr_pill(d, 8, top + 4, side_w - 16, row_h - 8, T->acc);
            else gfx_rect(d->b, 0, top, side_w, row_h, T->acc);
        }
        gfx_text(d->b, &F->m, 12, top + 26, S(labels[mi]), fg, bg);
    }

    // Sağ üst: durum etiketi + pil
    bool hv = ui_hv(u, d->now);
    int st_id = hv ? STR_HV
        : u->ahold_st ? STR_AHOLD
        : u->rel_on ? STR_REL
        : u->r.hold ? STR_HOLD
        : u->r.automode ? STR_AUTORANGE
        : (u->r.mode == MD_VAC || u->r.mode == MD_AAC) ? STR_TRMS
        : u->r.autorange ? STR_AUTORANGE : STR_MANUAL;
    uint16_t stc = hv ? T->warn : (u->ahold_st || u->rel_on) ? T->acc : T->dim;
    if (mat) dr_tag(d, &F->s, side_w + 12, 25, S(st_id), hv);
    else gfx_text(d->b, &F->s, side_w + 12, 25, S(st_id), stc, T->bg);
    dr_battery(d, 284, 14);

    // Sağ orta: büyük değer + altında birim
    char buf[12], m[40], v[12];
    bool lat = ui_latched(u, d->now);
    if (lat) ui_latched_fmt(u, buf);
    else ui_value(u, d->now, buf);
    const char *unit = lat ? ui_unit(u->cap_hold.unit) : u->ahold_st == 2 ? ui_unit(u->ahold_val.unit) : (u->have ? ui_unit(u->r.unit) : "");
    uint16_t vfg = lat ? T->dim : hv ? T->warn : T->fg;
    uint16_t ufg = lat ? T->dim : hv ? T->warn : T->acc;
    dr_right(d, &F->xl, 308, 122, buf, vfg, T->bg);
    if (*unit) dr_right(d, &F->u, 308, 160, unit, ufg, T->bg);

    int sec = ui_busy(u, d->now);
    if (sec >= 0) {
        busy_text(m, S(STR_MEASURING), sec > 999 ? 999 : sec);
        dr_mid(d, &F->m, side_w + (LCD_W - side_w) / 2, 166, m, T->acc, T->bg);
    }

    // Sağ alt: kısa devre uyarısı veya Min / Maks
    if (ui_short(u, d->now)) {
        gfx_rect(d->b, side_w, 184, LCD_W - side_w, 56, T->warn);
        dr_mid(d, &F->l, side_w + (LCD_W - side_w) / 2, 219, S(STR_SHORT), T->bg, T->warn);
        return;
    }
    if (!mat) gfx_rect(d->b, side_w + 12, 184, LCD_W - side_w - 24, 1, T->line);
    strcpy(v, "--");
    if (u->n) ui_fmt4(u->min4, u->r.decimals, v);
    gfx_text(d->b, &F->s, side_w + 12, 204, S(STR_MIN), T->dim, T->bg);
    gfx_text(d->b, &F->m, side_w + 12, 226, v, T->fg, T->bg);

    strcpy(v, "--");
    if (u->n) ui_fmt4(u->max4, u->r.decimals, v);
    dr_right(d, &F->s, 308, 204, S(STR_MAX), T->dim, T->bg);
    dr_right(d, &F->m, 308, 226, v, T->fg, T->bg);
}
