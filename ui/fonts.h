// SPDX-License-Identifier: GPL-3.0-or-later
// font_data.c, tools/mkfont.py tarafından assets/*.ttf'den üretilir.
#ifndef FONTS_H
#define FONTS_H
#include "gfx.h"
// s 13, m 16: Medium, tüm metin. l 22: Bold, tüm metin. u 30: Medium, birimler. xl 66, xxl 78: Medium, rakamlar.
// big: Medium, yalnızca rakamlar; Büyük görünümün değeri (boyutu tools/mkfont.py hesaplar).
typedef struct { font_t s, m, l, u, xl, xxl, big; } fontset_t;
enum { FONT_WALCF, FONT_DAECER, FONT_N };
extern const fontset_t fontsets[FONT_N];
#endif
