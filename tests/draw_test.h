// SPDX-License-Identifier: GPL-3.0-or-later
#include "../ui/draw.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static ui_t u;
static settings_t s;
#define PX(a, x, y) a[(y) * LCD_W + (x)]
static inline uint16_t *shot(int h) {
    uint16_t *o = malloc(LCD_W * LCD_H * 2);
    for (int y = 0; y < LCD_H; y += h) {
        band_t b = {o + y * LCD_W, y, h};
        ui_draw(&u, &b, 1000);
    }
    return o;
}
static inline int same(uint16_t *a, uint16_t *b) { int r = !memcmp(a, b, LCD_W * LCD_H * 2); free(a); free(b); return r; }
static inline int count(uint16_t c) { uint16_t *a = shot(24); int n = 0; for (int i = 0; i < LCD_W * LCD_H; i++) n += a[i] == c; free(a); return n; }
static inline void start(int screen, reading_t r) { settings_default(&s); ui_init(&u, &s); u.battery = 82; ui_feed(&u, &r, 900); u.screen = (uint8_t)screen; }
#define RD(st, v, dec, mode, unit) ((reading_t){st, v, dec, mode, unit, true, false, false})
