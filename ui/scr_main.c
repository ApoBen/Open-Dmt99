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

static void draw_resistor_code(const dc_t *d) {
    const ui_t *u = d->u;
    if (!u->set.res_code || !u->have || u->r.mode != MD_RES || u->r.st != RD_OK || (uint32_t)(d->now - u->t_rd) > UI_STALE_MS) return;
    if (u->r.value <= 0) return;
    // Ölçümü 0.1 Ω biriminde tamsayıya çevir (d_ohm = gerçek Ohm * 10)
    uint64_t val = (uint64_t)u->r.value;
    uint64_t mul = (u->r.unit == UN_MOHM) ? 10000000ULL : (u->r.unit == UN_KOHM) ? 10000ULL : (u->r.unit == UN_OHM) ? 10ULL : 0ULL;
    if (!mul) return;
    uint64_t div = 1ULL;
    for (int i = 0; i < u->r.decimals; i++) div *= 10ULL;
    uint64_t d_ohm = (val * mul + div / 2ULL) / div; // 220 Ω -> 2200
    if (d_ohm < 10ULL || d_ohm > 100000000ULL) return;

    static const uint8_t e24[24] = {10,11,12,13,15,16,18,20,22,24,27,30,33,36,39,43,47,51,56,62,68,75,82,91};
    // 0:Siyah, 1:Kahve, 2:Kırmızı, 3:Turuncu, 4:Sarı, 5:Yeşil, 6:Mavi, 7:Mor, 8:Gri, 9:Beyaz, 10:Altın
    static const uint16_t bcol[11] = {
        0x1082, 0x79E0, 0xD165, 0xF3E0, 0xFDE5, 0x3467, 0x1BB9, 0x78F4, 0x73AE, 0xF7BE, 0xDD66
    };
    uint64_t best_cand = 10ULL, best_err = ~0ULL;
    int best_b = 10, best_exp = 0;
    uint64_t p10 = 1ULL; // exp=-1 -> d_ohm = e24 * 1
    for (int exp = -1; exp <= 5; exp++) {
        for (int i = 0; i < 24; i++) {
            uint64_t cand = (uint64_t)e24[i] * p10;
            uint64_t diff = d_ohm > cand ? d_ohm - cand : cand - d_ohm;
            // Göreceli hata: diff * 1000 / cand
            uint64_t rel = (diff * 1000ULL) / cand;
            if (rel < best_err) { best_err = rel; best_cand = cand; best_b = e24[i]; best_exp = exp; }
        }
        p10 *= 10ULL;
    }
    int d1 = best_b / 10, d2 = best_b % 10;
    int mc = (best_exp < 0) ? 10 : best_exp;

    // 4-bantlı direnç çizimi (y=154..174, x=14..152)
    gfx_rect(d->b, 14, 163, 16, 2, 0x94B2);  // sol bacak
    gfx_rect(d->b, 136, 163, 16, 2, 0x94B2); // sağ bacak
    gfx_rect(d->b, 30, 155, 106, 18, 0xD613); // bej gövde
    gfx_rect(d->b, 42, 155, 10, 18, bcol[d1]);
    gfx_rect(d->b, 60, 155, 10, 18, bcol[d2]);
    gfx_rect(d->b, 78, 155, 10, 18, bcol[mc]);
    gfx_rect(d->b, 114, 155, 10, 18, bcol[10]); // Altın ±%5

    // Standart E24 etiketi (ör. "E24 220 Ω  5%")
    char lbl[24];
    int p = 0;
    lbl[p++] = 'E'; lbl[p++] = '2'; lbl[p++] = '4'; lbl[p++] = ' ';
    uint64_t n = best_cand;
    const char *suf = " \xCE\xA9"; // " Ω"
    if (n >= 10000000ULL) { n /= 1000000ULL; suf = " M\xCE\xA9"; }
    else if (n >= 10000ULL) { n /= 1000ULL; suf = " k\xCE\xA9"; }
    // n şu an 10x ölçekli (örn. 47 -> 4.7, 2200 -> 220.0)
    uint32_t ip = (uint32_t)(n / 10ULL), fp = (uint32_t)(n % 10ULL);
    char tmp[8]; int ti = 0;
    do { tmp[ti++] = (char)('0' + ip % 10u); ip /= 10u; } while (ip);
    while (ti > 0) lbl[p++] = tmp[--ti];
    if (fp) { lbl[p++] = '.'; lbl[p++] = (char)('0' + fp); }
    for (int i = 0; suf[i]; i++) lbl[p++] = suf[i];
    lbl[p++] = ' '; lbl[p++] = ' '; lbl[p++] = '5'; lbl[p++] = '%';
    lbl[p] = 0;
    gfx_text(d->b, &d->f->s, 162, 169, lbl, d->t->acc, d->t->bg);
}

void scr_main(const dc_t *d) {
    const theme_t *T = d->t;
    const fontset_t *F = d->f;
    const ui_t *u = d->u;
    char m[40], v[12];
    bool mat = dr_material(d);
    if (mat) dr_card(d, 6, 36, 308, 140, T->sf1);
    dr_head(d, 14, 25, 14, T->bg);
    dr_value(d, &F->xxl, 142, 306);
    int sec = ui_busy(u, d->now);
    if (sec >= 0) {
        busy_text(m, S(STR_MEASURING), sec > 999 ? 999 : sec);
        dr_mid(d, &F->m, 160, 170, m, T->acc, T->bg);
    } else {
        draw_resistor_code(d);
    }
    if (ui_short(u, d->now)) { // kısa devre şeridi
        gfx_rect(d->b, 0, 184, 320, 56, T->warn);
        dr_mid(d, &F->l, 160, 219, S(STR_SHORT), T->bg, T->warn);
        return;
    }
    if (mat) dr_card(d, 6, 186, 308, 50, T->sf2);
    else gfx_rect(d->b, 14, 184, 292, 1, T->line);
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
