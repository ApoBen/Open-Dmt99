// SPDX-License-Identifier: GPL-3.0-or-later
#include "sys.h"
#include "hw.h"
#include "io.h"
#define RCC 0x40021000u
#define IWDG 0x40003000u
#define STK 0xE000F000u // SysTick: 64 bit, HCLK/8; kesme kullanılmaz
#define PFIC_IENR 0xE000E100u
static uint32_t per_ms = 1000;

void usart1_c(void); // start.S içindeki sarmalayıcıdan çağrılır
void usart1_c(void) { uart_isr(); }
uint32_t now_ms(void) {
    uint32_t h, l;
    do { h = rd(STK + 12); l = rd(STK + 8); } while (h != rd(STK + 12));
    return (uint32_t)(((uint64_t)h << 32 | l) / per_ms);
}
void sys_feed(void) { wr(IWDG, 0xAAAA); }
// Bekçiyi beslemez: sayaç durursa cihaz donmaz, yeniden başlar.
void delay_ms(uint32_t n) { for (uint32_t t = now_ms(); now_ms() - t <= n;); }

static bool wait(uint32_t addr, uint32_t mask, uint32_t want) {
    for (int i = 0; i < 200000; i++) if ((rd(addr) & mask) == want) return true;
    return false;
}
// 8 MHz kristal x18 = 144 MHz; kristal çalışmazsa 8 MHz iç saatte kalır.
static uint32_t clock_init(void) {
    wr(RCC, rd(RCC) | 1);
    wait(RCC, 2, 2);
    wr(RCC + 4, 0); // iç saate geç: güncelleme bölümünün ayarı bilinmiyor
    wait(RCC + 4, 12, 0);
    wr(RCC, (rd(RCC) & ~(1u << 24)) | 1u << 16);
    wr(RCC + 8, 0); // saat kesmeleri kapalı
    if (!wait(RCC, 1u << 17, 1u << 17)) return 8000;
    wr(RCC + 4, 15u << 18 | 1u << 16 | 4u << 8); // x18, kristal, APB1 = 72 MHz
    wr(RCC, rd(RCC) | 1u << 24);
    if (!wait(RCC, 1u << 25, 1u << 25)) { wr(RCC + 4, 0); return 8000; }
    wr(RCC + 4, rd(RCC + 4) | 2);
    return wait(RCC + 4, 12, 8) ? 144000 : 8000;
}

void sys_init(void) {
    wr(RCC_APB2, rd(RCC_APB2) | 1u << 4);
    wr(PC + BSHR, 2);
    pin_mode(PC, 1, M_OUT); // gücü açık tut
    wr(IWDG, 0x5555); wr(IWDG + 4, 6); wr(IWDG + 8, 625); // 40 kHz / 256: yaklaşık 4 s
    wr(IWDG, 0xCCCC);
    sys_feed();
    for (uint32_t i = 0; i < 4; i++) wr(0xE000E180u + 4 * i, 0xFFFFFFFFu); // güncelleme bölümünden kalan kesmeleri kapat
    per_ms = clock_init() / 8;
    wr(STK, 0); wr(STK + 4, 0); wr(STK + 8, 0); wr(STK + 12, 0);
    wr(STK, 1);
    for (uint32_t i = 0; i < 4; i++) wr(0xE000E280u + 4 * i, 0xFFFFFFFFu); // bekleyenleri sil
    wr(PFIC_IENR + 4, 1u << (53 - 32));
    __asm__ volatile("csrsi mstatus, 8");
}

void power_off(void) {
    bl_set(0);
    beep_set(false);
    wr(PC + BCR, 2);
    for (;;) sys_feed(); // USB'ye takılıyken güç kesilmez, yeniden başlamasın
}
