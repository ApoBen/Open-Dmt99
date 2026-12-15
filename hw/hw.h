// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef HW_H
#define HW_H
#include "../ui/gfx.h"
#include <stdbool.h>
#include <stdint.h>
void delay_ms(uint32_t ms); // start.c'de
// lcd.c
void lcd_init(void);
void lcd_band(const band_t *b);
void lcd_rect(int x, int y, int w, int h, const uint16_t *px, int stride);
// pwm.c
void pwm_init(void);          // parlaklık 0, ses kapalı
void bl_set(int percent);     // ekran parlaklığı, 0..100'e sınırlanır
void beep_set(bool on);
void beep_freq(uint32_t hz);  // 0 = sustur ve varsayılan tona dön, >0 = PWM frekansı (Hz)
// uart.c
void uart_init(void);
void uart_isr(void);                  // USART1 kesmesinden çağrılır
int uart_frame(uint8_t out[13]);      // yeni paket varsa kopyalar, uzunluğunu verir; yoksa 0
void uart_command(uint8_t id);        // ölçüm çipine 10 baytlık komut
// keys.c: bit 0..4 = PC8..PC12, bit 5 = PC2
typedef struct { uint8_t raw, down; uint32_t t_raw, t_down; } keys_t; // sıfırlanmış başlar
void keys_init(void);
uint8_t keys_raw(void);                                   // basılı tuşlar
uint8_t keys_step(keys_t *k, uint8_t raw, uint32_t now);  // bu adımda yeni basılanlar
uint32_t keys_held(const keys_t *k, uint32_t now);        // tuş kümesi kaç ms'dir değişmeden basılı; basılı tuş yoksa 0
// diag.c: ilk denemede kullanılan sınama ekranı
typedef struct { uint8_t keys, seen; bool pa8; uint16_t battery_mv; uint8_t len, pkt[13]; uint32_t packets, seconds; } diag_t;
void diag_draw(const diag_t *d, band_t *b);
#endif
