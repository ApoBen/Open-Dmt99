// SPDX-License-Identifier: GPL-3.0-or-later
// Bant çizimi: 320x240 ekran, RAM'e sığması için 24 satırlık bantlar halinde çizilir.
#ifndef GFX_H
#define GFX_H
#include <stdint.h>

#define LCD_W 320
#define LCD_H 240
#define BAND_H 24

// px: LCD_W * h piksel, RGB565. y0: bandın ekrandaki ilk satırı.
typedef struct { uint16_t *px; int y0, h; } band_t;

// Piksel verisi 4 bit kapsama (0-15), satır satır, tools/rle.py ile sıkıştırılmış; her glif bayt sınırında başlar.
// x: kalem konumundan sola kenara, y: taban çizgisinden yukarı doğru üst kenara uzaklık.
typedef struct { uint32_t cp, off; uint8_t w, h; int8_t x, y; uint8_t adv; } glyph_t;
// g, cp'ye göre artan sıralı.
typedef struct { const glyph_t *g; uint16_t n; const uint8_t *px; } font_t;

// Tüm koordinatlar ekran koordinatıdır; bant ve ekran dışı kırpılır.
void gfx_rect(band_t *b, int x, int y, int w, int h, uint16_t c);
void gfx_line(band_t *b, int x0, int y0, int x1, int y1, uint16_t c);
// base: taban çizgisinin y'si. Dönen değer: yeni kalem x'i. Fontta olmayan veya bozuk karakter atlanır.
int gfx_text(band_t *b, const font_t *f, int x, int base, const char *utf8, uint16_t fg, uint16_t bg);
int gfx_text_w(const font_t *f, const char *utf8);
// cp glifinin tepesi (taban çizgisinden yukarı, piksel) ve yüksekliği; fontta yoksa ikisi de 0.
void gfx_glyph_box(const font_t *f, uint32_t cp, int *top, int *h);
#endif
