// SPDX-License-Identifier: GPL-3.0-or-later
#include "hw_test.h"
#include "../hw/pwm.c"
int main(void) {
    R(PC + CFGLR) = R(PA + CFGLR) = 0x44444444; pwm_init();
    assert((R(RCC_APB2) & 0x2014) == 0x2014 && (R(RCC_APB1) & 1));
    assert(mode(PC, 6) == M_AF && R(TIM8 + T_PSC) == 4799 && R(TIM8 + T_ATRLR) == 100 && (R(TIM8 + T_CHCTLR1) & 0xFF) == 0x78 && (R(TIM8 + T_CCER) & 3) == 1);
    assert((R(TIM8 + T_BDTR) & 0x8000) && (R(TIM8 + T_CTLR1) & 0x81) == 0x81 && R(TIM8 + T_CH1) == 100);
    assert(R(TIM2 + T_PSC) == 99 && R(TIM2 + T_ATRLR) == 383 && R(TIM2 + T_CH2) == 191 && (R(TIM2 + T_CHCTLR1) & 0xFF00) == 0x7800 && (R(TIM2 + T_CCER) & 0x30) == 0x10);
    assert(mode(PA, 1) == M_OUT && !(R(PA + OUTDR) & 2) && !(R(TIM2 + T_CTLR1) & 1)); // ses kapalı
    bl_set(70); assert(R(TIM8 + T_CH1) == 30); bl_set(-5); assert(R(TIM8 + T_CH1) == 100); bl_set(150); assert(R(TIM8 + T_CH1) == 0);
    beep_set(true); assert(mode(PA, 1) == M_AF && (R(TIM2 + T_CTLR1) & 1)); beep_set(false); assert(mode(PA, 1) == M_OUT && !(R(PA + OUTDR) & 2) && !(R(TIM2 + T_CTLR1) & 1));
    assert(mode(PA, 0) == 4 && mode(PA, 2) == 4 && mode(PC, 5) == 4 && mode(PC, 7) == 4);
    puts("test_pwm OK");
}
