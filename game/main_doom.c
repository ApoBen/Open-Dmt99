// SPDX-License-Identifier: GPL-3.0-or-later
// Open-DMT99 standalone Mini-DOOM firmware
#include "../hw/hw.h"
#include "../hw/sys.h"
#include "doom.h"

int main(void) {
    static uint16_t px[LCD_W * BAND_H];
    static doom_t g;
    static keys_t k;

    sys_init();
    keys_init();
    pwm_init();
    lcd_init();
    doom_init(&g);

    uint32_t last = now_ms();
    for (bool first = true;; first = false) {
        uint32_t now = now_ms();
        uint32_t dt = now - last;
        if (dt < 16) {
            sys_feed();
            continue;
        }
        last = now;

        uint8_t raw = keys_raw();
        keys_step(&k, raw, now);
        if ((k.down & DOOM_K_POWER) && keys_held(&k, now) >= 1000) {
            beep_set(false);
            power_off();
        }

        doom_step(&g, k.down, dt);
        beep_set(g.beep_ms > 0);

        for (int y = 0; y < LCD_H; y += BAND_H) {
            band_t b = { px, y, BAND_H };
            doom_draw(&g, &b);
            lcd_band(&b);
            sys_feed();
        }
        if (first) bl_set(80);
    }
}
