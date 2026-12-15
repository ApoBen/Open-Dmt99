// SPDX-License-Identifier: GPL-3.0-or-later
// Open-DMT99 standalone Minimal NES Emulator firmware
#include "../hw/hw.h"
#include "../hw/sys.h"
#include "nes.h"

static uint8_t dmt_keys_to_nes_pad(uint8_t k) {
    uint8_t pad = 0;
    if (k & NES_K_AUTO) pad |= NES_BTN_A;
    if (k & NES_K_HOLD) pad |= NES_BTN_UP;
    if (k & NES_K_NCV)  pad |= NES_BTN_DOWN;
    if (k & NES_K_A)    pad |= NES_BTN_LEFT;
    if (k & NES_K_V)    pad |= NES_BTN_RIGHT;
    return pad;
}

int main(void) {
    static uint16_t px[LCD_W * BAND_H];
    static nes_t nes;
    static keys_t k;

    sys_init();
    keys_init();
    pwm_init();
    lcd_init();
    nes_load_builtin(&nes);

    uint32_t next_frame = now_ms();
    for (bool first = true;; first = false) {
        uint32_t now = now_ms();
        if ((int32_t)(now - next_frame) < 0) {
            sys_feed();
            continue;
        }
        next_frame = now + 16; // ~60 Hz frame pacing

        keys_step(&k, keys_raw(), now);
        if ((k.down & NES_K_POWER) && keys_held(&k, now) >= 1000) {
            power_off();
        }

        nes_frame(&nes, dmt_keys_to_nes_pad(k.down));

        for (int y = 0; y < LCD_H; y += BAND_H) {
            band_t b = { px, y, BAND_H };
            nes_draw(&nes, &b);
            lcd_band(&b);
            sys_feed();
        }
        if (first) bl_set(80);
    }
}
