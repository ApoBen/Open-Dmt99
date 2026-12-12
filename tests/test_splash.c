// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw_test.h"
static uint16_t *splash(int h, uint32_t ms) {
    uint16_t *o = malloc(LCD_W * LCD_H * 2);
    for (int y = 0; y < LCD_H; y += h) { band_t b = {o + y * LCD_W, y, h}; ui_splash(&u, &b, ms); }
    return o;
}
int main(void) {
    for (int k = 0; k < SPLASH_N; k++) for (int t = 0; t < THEME_N; t++) {
        settings_default(&s); s.splash = (uint8_t)k; s.theme = (uint8_t)t; ui_init(&u, &s);
        assert(same(splash(24, 600), splash(240, 600)) && same(splash(24, 600), splash(24, 4000000000u)));
        assert(!same(splash(24, 0), splash(24, 600)));
    }
    s.splash = SPLASH_CUSTOM; ui_init(&u, &s); uint16_t *a = splash(24, 600); u.set.splash = SPLASH_GOKTURK; assert(same(a, splash(24, 600)));
    puts("test_splash OK");
}
