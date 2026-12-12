// SPDX-License-Identifier: GPL-3.0-or-later
#include "adc.h"
#include "io.h"
#define ADC1 0x40012400u
#define CTLR2 (ADC1 + 8)

static void wait_clear(uint32_t mask) { for (int i = 0; i < 100000 && (rd(CTLR2) & mask); i++) {} }

void adc_init(void) {
    wr(RCC_APB2, rd(RCC_APB2) | 1u << 9 | 1u << 4);
    wr(0x40021004u, rd(0x40021004u) | 3u << 14); // ADC saati /8
    pin_mode(PC, 0, M_ANALOG);
    wr(ADC1 + 4, 0);
    wr(ADC1 + 0x0C, 7);   // kanal 10, en uzun örnekleme
    wr(ADC1 + 0x2C, 0);   // tek dönüşüm
    wr(ADC1 + 0x34, 10);
    uint32_t c = 7u << 17 | 1u << 20 | 1; // yazılımla başlatılır
    wr(CTLR2, c);
    for (int i = 0; i < 1000; i++) (void)rd(CTLR2); // açılma süresi
    wr(CTLR2, c | 8); wait_clear(8);
    wr(CTLR2, c | 4); wait_clear(4);
}

uint16_t battery_mv(void) {
    uint32_t sum = 0;
    for (int i = 0; i < 16; i++) {
        int n = 100000;
        wr(CTLR2, rd(CTLR2) | 1u << 22);
        while (!(rd(ADC1) & 2)) if (!--n) return 0;
        sum += rd(ADC1 + 0x4C) & 0xFFF;
    }
    return (uint16_t)(sum * 6600 >> 16);
}

uint8_t battery_percent(uint16_t mv) {
    static const uint16_t t[11] = {3300, 3600, 3680, 3730, 3770, 3810, 3860, 3930, 4000, 4070, 4150};
    if (mv <= t[0]) return 0;
    for (int i = 1; i < 11; i++) if (mv < t[i]) return (uint8_t)(10 * (i - 1) + 10 * (mv - t[i - 1]) / (t[i] - t[i - 1]));
    return 100;
}
