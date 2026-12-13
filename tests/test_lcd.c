// SPDX-License-Identifier: GPL-3.0-or-later
#include "hw_test.h"
#include "../hw/lcd.c"
#define D 0x10000u
static const uint32_t want[] = {0x11, 0x36, D|0x60, 0x3A, D|5, 0xB2, D|12, D|12, D|0, D|0x33, D|0x33, 0xB7, D|0x35, 0xBB, D|0x28, 0xC0, D|0x2C, 0xC2, D|1, 0xC3, D|0x0B, 0xC4, D|0x20, 0xC6, D|0x0F,
    0xD0, D|0xA4, D|0xA1, 0xE0, D|0xD0, D|1, D|8, D|15, D|17, D|0x2A, D|0x36, D|0x55, D|0x44, D|0x3A, D|11, D|6, D|17, D|0x20,
    0xE1, D|0xD0, D|2, D|7, D|10, D|11, D|0x18, D|0x34, D|0x43, D|0x4A, D|0x2B, D|0x1B, D|0x1C, D|0x22, D|0x1F};
int main(void) {
    R(PC + CFGLR) = R(PC + CFGHR) = R(PB + CFGLR) = R(PB + CFGHR) = 0x44444444;
    lcd_init();
    assert((R(RCC_APB2) & 0x18) == 0x18 && resets == 1 && waited >= 160);
    for (int i = 0; i < 16; i++) assert(mode(PB, i) == M_OUT);
    assert(mode(PC, 3) == M_OUT && mode(PC, 4) == M_OUT && mode(PC, 5) == M_OUT && mode(PC, 7) == M_OUT && mode(PC, 13) == M_OUT && mode(PC, 6) == 4 && mode(PC, 1) == 4 && mode(PC, 8) == 4);
    int n = sizeof want / sizeof *want; assert(!memcmp(lcd, want, sizeof want));
    // sonra bütün ekran siyah yapılır, en son ekran açılır
    static const uint32_t win[] = {0x2A, D|0, D|0, D|1, D|0x3F, 0x2B, D|0, D|0, D|0, D|0xEF, 0x2C};
    assert(!memcmp(lcd + n, win, sizeof win)); n += 11;
    for (int i = 0; i < 320 * 240; i++) assert(lcd[n + i] == D);
    n += 320 * 240; assert(nlcd == n + 1 && lcd[n] == 0x29);
    assert(R(PC + OUTDR) & 1u << 4); // seçme bacağı boşta
    static uint16_t px[320 * 24]; for (int i = 0; i < 320 * 24; i++) px[i] = (uint16_t)(i * 7);
    band_t b = {px, 216, 24}; nlcd = 0; lcd_band(&b);
    static const uint32_t w2[] = {0x2A, D|0, D|0, D|1, D|0x3F, 0x2B, D|0, D|216, D|0, D|239, 0x2C};
    assert(nlcd == 11 + 320 * 24 && !memcmp(lcd, w2, sizeof w2));
    for (int i = 0; i < 320 * 24; i++) assert(lcd[11 + i] == (D | px[i]));
    assert(R(PC + OUTDR) & 1u << 4);
    // lcd_rect: kısmi dikdörtgen pencere + stride ile piksel akışı
    nlcd = 0; lcd_rect(240, 48, 80, 10, px + 240, 320);
    static const uint32_t w3[] = {0x2A, D|0, D|240, D|1, D|0x3F, 0x2B, D|0, D|48, D|0, D|57, 0x2C};
    assert(nlcd == 11 + 80 * 10 && !memcmp(lcd, w3, sizeof w3));
    for (int r = 0; r < 10; r++)
        for (int c = 0; c < 80; c++)
            assert(lcd[11 + r * 80 + c] == (D | px[r * 320 + 240 + c]));
    assert(R(PC + OUTDR) & 1u << 4);
    nlcd = 0; lcd_rect(0, 0, 0, 10, px, 320); lcd_rect(0, 0, 10, 0, px, 320);
    assert(nlcd == 0);
    puts("test_lcd OK");
}
