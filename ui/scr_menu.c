// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw.h"
#include <string.h>

// Sayıyı yazar (en çok 3 hane), bitiş işaretçisini verir
static char *num(char *o, int v) {
    if (v > 99) *o++ = (char)('0' + v / 100 % 10);
    if (v > 9) *o++ = (char)('0' + v / 10 % 10);
    *o++ = (char)('0' + v % 10);
    return o;
}

// Yüzde metni: TR "%70", diğer "70%"
static const char *pct(char *o, int v, int lang) {
    char *e = o;
    if (lang == LANG_TR) *e++ = '%';
    e = num(e, v);
    if (lang != LANG_TR) *e++ = '%';
    *e = 0;
    return o;
}

// i. satırın değer metni
static const char *val(const dc_t *d, int i, char *buf) {
    const settings_t *s = &d->u->set;
    switch (i) {
    case MI_LANG: return S(STR_LANG_NAME);
    case MI_THEME: return S(STR_THEME_NAVY + s->theme);
    case MI_STYLE: return S(STR_STYLE_CLASSIC + s->style);
    case MI_FONT: return S(STR_FONT_WALCF + s->font);
    case MI_BRIGHT: return pct(buf, s->brightness, s->lang);
    case MI_OFF:
        if (!s->off_min) return S(STR_OFF);
        *num(buf, s->off_min) = ' ';
        strcpy(buf + (s->off_min > 9 ? 3 : 2), S(STR_MINUTES));
        return buf;
    case MI_START: return S(s->start_last ? STR_START_LAST : STR_START_AUTO);
    case MI_SPLASH: return S(STR_SPLASH_GOKTURK + s->splash);
    case MI_BUZZER: return S(s->buzzer ? STR_ON : STR_OFF);
    case MI_VIEW: return S(STR_VIEW_MAIN + s->view);
    case MI_AHOLD: *num(buf, s->ahold_s) = ' '; strcpy(buf + 2, S(STR_SEC)); return buf;
    case MI_RES_CODE: return S(s->res_code ? STR_ON : STR_OFF);
    case MI_WIFI: return S(s->wifi_en ? STR_ON : STR_OFF);
    case MI_BLE: return S(s->ble_en ? STR_ON : STR_OFF);
    case MI_GALLERY: return S(STR_INFO_OPEN);
    default: return S(STR_INFO_OPEN);
    }
}

void scr_menu(const dc_t *d) {
    const theme_t *T = d->t;
    static const int lab[MI_N] = {STR_LANGUAGE, STR_THEME, STR_STYLE, STR_FONT, STR_BRIGHTNESS, STR_AUTO_OFF, STR_START_MODE, STR_SPLASH, STR_BUZZER, STR_VIEW, STR_RES_CODE, STR_AHOLD_TIME, STR_WIFI, STR_BLE, STR_GALLERY, STR_INFO};
    char buf[24];
    gfx_text(d->b, &d->f->l, 14, 22, S(STR_SETTINGS), T->fg, T->bg);
    if (dr_material(d)) dr_card(d, 2, 30, 312, 206, T->sf1); // seçili satır bunun üstünde hap olur
    enum { VIS = 9, ROW_H = 22 };
    int first = 0;
    if (d->u->sel >= VIS) first = d->u->sel - VIS + 1;
    if (first > MI_N - VIS) first = MI_N - VIS;
    for (int r = 0; r < VIS && first + r < MI_N; r++) {
        int i = first + r;
        int top = 34 + r * ROW_H;
        bool sel = i == d->u->sel;
        uint16_t bg = sel ? T->pan : T->bg;
        if (sel && dr_material(d)) dr_pill(d, 4, top + 1, 306, ROW_H - 2, T->sf2);
        else if (sel) {
            gfx_rect(d->b, 0, top, 314, ROW_H, T->pan);
            gfx_rect(d->b, 0, top, 3, ROW_H, T->acc);
        }
        gfx_text(d->b, &d->f->m, 14, top + 16, S(lab[i]), T->fg, bg);
        if (i == MI_THEME) {
            // Tema satırı: yazı yerine 9 renkli kutu (aktif tema çerçeveli ve büyük)
            static const uint16_t sw[THEME_N] = {
                0x2297u, // Lacivert (#2050b8)
                0xFFFEu, // Kağıt (#f8f8f0)
                0xFBC0u, // Turuncu (#ff7a00)
                0x3F4Fu, // Yeşil (#38e878)
                0x073Fu, // OLED Camgöbeği (#00e5ff)
                0xF9C9u, // Kırmızı (#ff3848)
                0xC31Fu, // Mor (#c060ff)
                0xFE85u, // Amber Sarı (#ffd028)
                0x7ED6u, // Nane (#7fdbb0)
            };
            for (int ti = 0; ti < THEME_N; ti++) {
                int sx = 162 + ti * 16;
                bool active = (ti == d->u->set.theme);
                if (active) {
                    gfx_rect(d->b, sx - 2, top + 2, 16, 18, T->fg);
                    gfx_rect(d->b, sx, top + 4, 12, 14, sw[ti]);
                } else {
                    gfx_rect(d->b, sx, top + 5, 12, 12, T->line);
                    gfx_rect(d->b, sx + 1, top + 6, 10, 10, sw[ti]);
                }
            }
        } else {
            dr_right(d, &d->f->m, 304, top + 16, val(d, i, buf), sel ? T->acc : T->dim, bg);
        }
    }
    // Sağ kenarda ince kaydırma çubuğu
    if ((int)MI_N > VIS) {
        int track_h = VIS * ROW_H;
        int thumb_h = (track_h * VIS) / MI_N;
        int thumb_y = 34 + ((track_h - thumb_h) * first) / (MI_N - VIS);
        gfx_rect(d->b, 316, 34, 2, track_h, T->pan);
        gfx_rect(d->b, 316, thumb_y, 2, thumb_h, T->acc);
    }
}

void scr_charge(const dc_t *d) {
    const theme_t *T = d->t;
    int p = d->u->battery > 100 ? 100 : d->u->battery;
    char buf[8];
    if (dr_material(d)) dr_card(d, 20, 24, 280, 206, T->sf1);
    dr_mid(d, &d->f->l, 160, 58, S(STR_CHARGING), T->fg, T->bg);
    dr_mid(d, &d->f->xl, 160, 124, pct(buf, p, d->u->set.lang), T->fg, T->bg);
    dr_mid(d, &d->f->l, 160, 190, S(STR_NO_MEASURE), T->warn, T->bg);
    dr_mid(d, &d->f->m, 160, 216, S(STR_UNPLUG), T->dim, T->bg);
    if (dr_material(d)) {
        dr_pill(d, 60, 142, 200, 10, T->sf2);
        dr_pill(d, 60, 142, 2 * p, 10, T->acc);
    } else {
        gfx_rect(d->b, 60, 144, 200, 6, T->pan);
        gfx_rect(d->b, 60, 144, 2 * p, 6, T->acc);
    }
}
