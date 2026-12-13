// SPDX-License-Identifier: GPL-3.0-or-later
#define OWN_RD
#include "hw_test.h"
static uint32_t stat, data; static uint8_t sent[32]; static int nsent, datar_reads;
uint32_t rd(uint32_t a) {
    if (a == USART1 + U_STATR) { if (R(USART1 + U_DATAR) != 0xFFFF) { sent[nsent++ % 32] = (uint8_t)R(USART1 + U_DATAR); R(USART1 + U_DATAR) = 0xFFFF; } return stat | 0xC0; } // TXE, TC hazır
    if (a == USART1 + U_DATAR) { datar_reads++; return data; }
    return R(a);
}
#include "../hw/uart.c"
static void byte(uint8_t b) { stat = 0x20; data = b; uart_isr(); stat = 0; }
static void idle(void) { int n = datar_reads; stat = 0x10; uart_isr(); assert(datar_reads > n); stat = 0; } // IDLE, DATAR okununca temizlenir
int main(void) {
    R(PA + CFGHR) = 0x44444444; R(USART1 + U_DATAR) = 0xFFFF; uint8_t o[13];
    uart_init();
    assert((R(RCC_APB2) & 0x4004) == 0x4004 && mode(PA, 9) == M_AF && mode(PA, 10) == M_FLOAT && mode(PA, 8) == 4 && R(USART1 + U_BRR) == 15000);
    assert((R(USART1 + U_CTLR1) & 0x203C) == 0x203C && !(R(USART1 + U_CTLR1) & 0xC0)); // UE, RXNEIE, IDLEIE, TE, RE; gönderme kesmesi yok
    assert(uart_frame(o) == 0); idle(); assert(uart_frame(o) == 0); // boş hat paket değildir
    for (int i = 0; i < 12; i++) byte((uint8_t)(i + 1));
    assert(uart_frame(o) == 0); idle(); assert(uart_frame(o) == 12 && o[0] == 1 && o[11] == 12 && uart_frame(o) == 0);
    for (int i = 0; i < 40; i++) byte(9);
    idle(); assert(uart_frame(o) == 0); // 13'ten uzun paket atılır
    byte(1); idle(); byte(2); byte(3); idle(); assert(uart_frame(o) == 2 && o[0] == 2 && o[1] == 3); // okunmayan eskinin yerine yenisi
    byte(5); idle(); byte(6); assert(uart_frame(o) == 1 && o[0] == 5); idle(); assert(uart_frame(o) == 1 && o[0] == 6); // gelen yarım paket hazır olanı bozmaz
    // 0x5A 0xA5 ölçüm paketi 12. baytta IDLE beklemeden hazır olur; 13. bayt ve IDLE tekrar yayınlamaz
    byte(0x5A); byte(0xA5); for (int i = 2; i < 12; i++) byte((uint8_t)i);
    assert(uart_frame(o) == 12 && o[0] == 0x5A && o[1] == 0xA5 && o[11] == 11);
    byte(0xEE); idle(); assert(uart_frame(o) == 0);
    nsent = 0; uart_command(0x0C); rd(USART1 + U_STATR); static const uint8_t w[10] = {0xAA, 0x55, 5, 0x0C, 0, 0, 0, 0, 0, 0x11}; assert(nsent == 10 && !memcmp(sent, w, 10));
    puts("test_uart OK");
}
