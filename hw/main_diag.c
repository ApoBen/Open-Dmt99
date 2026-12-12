// SPDX-License-Identifier: GPL-3.0-or-later
// İlk deneme: yalnızca sınama ekranı. Ölçüm göstermez, flash'a yazmaz.
#include "hw.h"
#include "io.h"
#include "sys.h"

int main(void) {
    static uint16_t px[LCD_W * BAND_H];
    static diag_t d;
    static keys_t k;
    sys_init();
    keys_init();
    wr(RCC_APB2, rd(RCC_APB2) | 4);
    pin_mode(PA, 8, M_FLOAT);
    pwm_init();
    lcd_init();
    uart_init();
    for (bool first = true;; first = false) {
        uint8_t f[13];
        int n = uart_frame(f);
        if (n) { d.len = (uint8_t)n; d.packets++; for (int i = 0; i < n; i++) d.pkt[i] = f[i]; }
        uint32_t t = now_ms();
        keys_step(&k, keys_raw(), t);
        d.keys = k.down; d.seen |= k.down; d.seconds = t / 1000; d.pa8 = rd(PA + INDR) >> 8 & 1;
        for (int y = 0; y < LCD_H; y += BAND_H) { band_t b = {px, y, BAND_H}; diag_draw(&d, &b); lcd_band(&b); sys_feed(); }
        if (first) bl_set(70); // ilk kare hazır olunca ışık açılır
        if (keys_held(&k, now_ms()) >= 3000) power_off();
    }
}
