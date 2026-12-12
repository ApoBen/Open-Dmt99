// SPDX-License-Identifier: GPL-3.0-or-later
// CH32V303 yazmaçları. Bütün erişim wr/rd ile yapılır; testte HOST tanımlıdır ve bunlar taklit edilir.
#ifndef IO_H
#define IO_H
#include <stdbool.h>
#include <stdint.h>
#ifdef HOST
void wr(uint32_t addr, uint32_t v);
uint32_t rd(uint32_t addr);
#else
static inline void wr(uint32_t addr, uint32_t v) { *(volatile uint32_t *)addr = v; }
static inline uint32_t rd(uint32_t addr) { return *(volatile uint32_t *)addr; }
#endif
#define PA 0x40010800u
#define PB 0x40010C00u
#define PC 0x40011000u
enum { CFGLR = 0, CFGHR = 4, INDR = 8, OUTDR = 12, BSHR = 16, BCR = 20 }; // GPIO; BSHR bit yazınca 1, BCR bit yazınca 0 yapar
#define RCC_APB2 0x40021018u // bit 2 PA, 3 PB, 4 PC, 13 TIM8, 14 USART1
#define RCC_APB1 0x4002101Cu // bit 0 TIM2
#define TIM2 0x40000000u
#define TIM8 0x40013400u
enum { T_CTLR1 = 0, T_SWEVGR = 0x14, T_CHCTLR1 = 0x18, T_CCER = 0x20, T_PSC = 0x28, T_ATRLR = 0x2C, T_CH1 = 0x34, T_CH2 = 0x38, T_BDTR = 0x44 };
#define USART1 0x40013800u
enum { U_STATR = 0, U_DATAR = 4, U_BRR = 8, U_CTLR1 = 12 };
enum { M_ANALOG = 0, M_OUT = 3, M_FLOAT = 4, M_PULL = 8, M_AF = 11 }; // 4 bitlik bacak modu (çıkışlar 50 MHz, push-pull)
static inline void pin_mode(uint32_t port, int pin, uint32_t mode) {
    uint32_t a = port + (pin < 8 ? CFGLR : CFGHR), s = (uint32_t)(pin & 7) * 4;
    wr(a, (rd(a) & ~(15u << s)) | mode << s);
}
#endif
