// SPDX-License-Identifier: GPL-3.0-or-later
// Ekran dosyalarının ortak çizim yardımcıları.
#ifndef DRAW_H
#define DRAW_H
#include "fonts.h"
#include "lang.h"
#include "theme.h"
#include "ui.h"
typedef struct { const ui_t *u; band_t *b; const theme_t *t; const fontset_t *f; uint32_t now; } dc_t;
#define S(id) tr(d->u->set.lang, (id))
// draw.c. base: yazının taban çizgisi; bg: yazının arkasındaki gerçek renk
void dr_right(const dc_t *d, const font_t *f, int right, int base, const char *s, uint16_t fg, uint16_t bg);
void dr_mid(const dc_t *d, const font_t *f, int cx, int base, const char *s, uint16_t fg, uint16_t bg);
void dr_battery(const dc_t *d, int x, int y);
void dr_disc(const dc_t *d, int cx, int cy, int r, uint16_t c);
void dr_value(const dc_t *d, const font_t *f, int base, int right);      // büyük değer + birim
void dr_value_parts(const dc_t *d, char buf[12], const char **unit, uint16_t *fg, uint16_t *ufg); // değer metni, birim, renkler (kilitli, HV)
void dr_head(const dc_t *d, int x, int base, int bat_y, uint16_t bg);    // başlık, etkin değer, durum, pil
bool dr_material(const dc_t *d);                                         // Material stili seçili mi
void dr_card(const dc_t *d, int x, int y, int w, int h, uint16_t c);     // 10 px köşeli dolgu (Material paneli)
void dr_pill(const dc_t *d, int x, int y, int w, int h, uint16_t c);     // r = h/2 hap dolgu (Material etiketi, seçim)
void dr_tag(const dc_t *d, const font_t *f, int x, int base, const char *s, bool alert); // Material etiketi: hap + yazı (alert: uyarı rengi)
// scr_*.c: zemin önceden t->bg ile boyanmıştır
void scr_main(const dc_t *d);
void scr_list(const dc_t *d);
void scr_live(const dc_t *d);
void scr_graph(const dc_t *d);
void scr_menu(const dc_t *d);
void scr_charge(const dc_t *d);
void scr_info(const dc_t *d);
void scr_big(const dc_t *d);
#endif
