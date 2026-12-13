// SPDX-License-Identifier: GPL-3.0-or-later
#include "hw.h"
#include "io.h"

static uint8_t rx[13], n, bad, emitted;       // alınan paket (yalnız kesme)
static volatile uint8_t ready[13], rlen;      // hazır paket
static volatile uint32_t seq;                 // her yazımda iki artar
static uint32_t seen;                         // ana döngünün gördüğü seq

void uart_init(void) {
    wr(RCC_APB2, rd(RCC_APB2) | 1u << 2 | 1u << 14); // PA, USART1
    pin_mode(PA, 9, M_AF);
    pin_mode(PA, 10, M_FLOAT);
    wr(USART1 + U_BRR, 15000);
    wr(USART1 + U_CTLR1, 0x203C); // UE, RXNEIE, IDLEIE, TE, RE
}

void uart_isr(void) {
    uint32_t s = rd(USART1 + U_STATR);
    if (s & 0x20) {                    // RXNE
        uint8_t b = (uint8_t)rd(USART1 + U_DATAR);
        if (n < 13) rx[n++] = b;
        else bad = 1;                  // 13 bayttan uzun
        // 0x5A 0xA5 ölçüm paketi 12 baytta tamamdır: 13. baytı ve IDLE'ı beklemeden hemen yayınla
        if (!bad && !emitted && n == 12 && rx[0] == 0x5A && rx[1] == 0xA5) {
            seq++;
            for (uint8_t i = 0; i < 12; i++) ready[i] = rx[i];
            rlen = 12;
            seq++;
            emitted = 1;
        }
    } else if (s & 0x18) {
        (void)rd(USART1 + U_DATAR);    // IDLE / taşma bayrağını temizle
    }
    if (s & 0x10) {                    // IDLE: paket sonu
        if (n && !bad && !emitted) {
            seq++;
            for (uint8_t i = 0; i < n; i++) ready[i] = rx[i];
            rlen = n;
            seq++;
        }
        n = 0;
        bad = 0;
        emitted = 0;
    }
}

int uart_frame(uint8_t out[13]) {
    uint32_t a;
    uint8_t l;
    do {                               // kopya sırasında yenisi gelirse tekrarla
        a = seq;
        l = rlen;
        for (uint8_t i = 0; i < l; i++) out[i] = ready[i];
    } while (a != seq);
    if (a == seen) return 0;           // yeni paket yok
    seen = a;
    return l;
}

void uart_command(uint8_t id) {
    const uint8_t f[10] = {0xAA, 0x55, 5, id, 0, 0, 0, 0, 0, (uint8_t)(id + 5)};
    for (int i = 0; i < 10; i++) {
        uint32_t t = 100000;
        while (!(rd(USART1 + U_STATR) & 0x80))
            if (!--t) return;          // zaman aşımı: komutu bırak
        wr(USART1 + U_DATAR, f[i]);
    }
}
