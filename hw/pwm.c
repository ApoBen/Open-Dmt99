// SPDX-License-Identifier: GPL-3.0-or-later
#include "hw.h"
#include "io.h"

// Parlaklık: ters PWM, T_CH1 = 100 - yüzde (100 = kapalı)
void bl_set(int percent) {
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    wr(TIM8 + T_CH1, (uint32_t)(100 - percent));
}

void beep_set(bool on) {
    if (on) {
        wr(TIM2 + T_CTLR1, rd(TIM2 + T_CTLR1) | 1u);
        pin_mode(PA, 1, M_AF);
    } else {
        wr(PA + BCR, 1u << 1);
        pin_mode(PA, 1, M_OUT);
        wr(TIM2 + T_CTLR1, rd(TIM2 + T_CTLR1) & ~1u);
    }
}

void beep_freq(uint32_t hz) {
    if (hz < 40u) {
        beep_set(false);
        wr(TIM2 + T_ATRLR, 383);
        wr(TIM2 + T_CH2, 345);
        return;
    }
    if (hz > 8000u) hz = 8000u;
    uint32_t arr = 1440000u / hz;
    if (arr < 10u) arr = 10u;
    wr(TIM2 + T_ATRLR, arr);
    wr(TIM2 + T_CH2, (arr * 9u) / 10u);
    wr(TIM2 + T_SWEVGR, 1);
    beep_set(true);
}

void pwm_init(void) {
    wr(RCC_APB2, rd(RCC_APB2) | 1u << 2 | 1u << 4 | 1u << 13); // PA, PC, TIM8
    wr(RCC_APB1, rd(RCC_APB1) | 1u);                           // TIM2
    // TIM8 kanal 1: ekran ışığı
    wr(TIM8 + T_PSC, 4799);
    wr(TIM8 + T_ATRLR, 100);
    wr(TIM8 + T_CHCTLR1, (rd(TIM8 + T_CHCTLR1) & ~0xFFu) | 0x78u);
    wr(TIM8 + T_CCER, rd(TIM8 + T_CCER) | 1u);
    wr(TIM8 + T_BDTR, rd(TIM8 + T_BDTR) | 1u << 15);
    bl_set(0);                   // önce kapalı, ekran yanıp sönmesin
    wr(TIM8 + T_SWEVGR, 1);
    wr(TIM8 + T_CTLR1, rd(TIM8 + T_CTLR1) | 0x81u);
    pin_mode(PC, 6, M_AF);
    // TIM2 kanal 2: zil (başlatılmaz)
    wr(TIM2 + T_PSC, 99);
    wr(TIM2 + T_ATRLR, 383);
    wr(TIM2 + T_CH2, 345); // %10 doluluk: %50 kulak tırmalıyor
    wr(TIM2 + T_CHCTLR1, (rd(TIM2 + T_CHCTLR1) & ~0xFF00u) | 0x7800u);
    wr(TIM2 + T_CCER, rd(TIM2 + T_CCER) | 1u << 4);
    beep_set(false);
}
