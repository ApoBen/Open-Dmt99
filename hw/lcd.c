// SPDX-License-Identifier: GPL-3.0-or-later
#include "hw.h"
#include "io.h"

#define V 0x100u // veri işareti
// Komut/veri tablosu (0x11'den sonra)
static const uint16_t tab[] = {0x36, V|0x60, 0x3A, V|5, 0xB2, V|12, V|12, V|0, V|0x33, V|0x33, 0xB7, V|0x35, 0xBB, V|0x28, 0xC0, V|0x2C, 0xC2, V|1, 0xC3, V|0x0B, 0xC4, V|0x20, 0xC6, V|0x0F,
    0xD0, V|0xA4, V|0xA1, 0xE0, V|0xD0, V|1, V|8, V|15, V|17, V|0x2A, V|0x36, V|0x55, V|0x44, V|0x3A, V|11, V|6, V|17, V|0x20,
    0xE1, V|0xD0, V|2, V|7, V|10, V|11, V|0x18, V|0x34, V|0x43, V|0x4A, V|0x2B, V|0x1B, V|0x1C, V|0x22, V|0x1F};

// Tek aktarım: v bit 8 = veri, alt 8 bit = değer
static void put(uint32_t v) {
    wr(PC + (v & V ? BSHR : BCR), 1u << 5);
    wr(PC + BCR, 1u << 4);
    wr(PB + OUTDR, v & 0xFF);
    wr(PC + BCR, 1u << 13);
    wr(PC + BSHR, 1u << 13);
    wr(PC + BSHR, 1u << 4);
}

// Piksel döngüsü: seçme alçak, veri modu sabit; adım 0 ise aynı değer
static void pix(const uint16_t *p, uint32_t n, uint32_t adim) {
    wr(PC + BCR, 1u << 4);
    wr(PC + BSHR, 1u << 5);
    for (; n; n--, p += adim) {
        wr(PB + OUTDR, *p);
        wr(PC + BCR, 1u << 13);
        wr(PC + BCR, 1u << 13); // darbe genişliği
        wr(PC + BSHR, 1u << 13);
    }
    wr(PC + BSHR, 1u << 4);
}

// Pencere: x0..x1, y0..y1
static void pencere_xy(int x0, int y0, int x1, int y1) {
    put(0x2A); put(V | ((uint32_t)x0 >> 8)); put(V | ((uint32_t)x0 & 0xFF));
    put(V | ((uint32_t)x1 >> 8)); put(V | ((uint32_t)x1 & 0xFF));
    put(0x2B); put(V | ((uint32_t)y0 >> 8)); put(V | ((uint32_t)y0 & 0xFF));
    put(V | ((uint32_t)y1 >> 8)); put(V | ((uint32_t)y1 & 0xFF));
    put(0x2C);
}

void lcd_init(void) {
    static const uint16_t sifir;
    wr(RCC_APB2, rd(RCC_APB2) | 3u << 3);
    wr(PB + BSHR, 0xFFFF);
    wr(PC + BSHR, 1u << 3 | 1u << 4 | 1u << 5 | 1u << 7 | 1u << 13);
    for (int i = 0; i < 16; i++) pin_mode(PB, i, M_OUT);
    pin_mode(PC, 3, M_OUT); pin_mode(PC, 4, M_OUT); pin_mode(PC, 5, M_OUT);
    pin_mode(PC, 7, M_OUT); pin_mode(PC, 13, M_OUT);
    delay_ms(10); wr(PC + BCR, 1u << 3); delay_ms(20); wr(PC + BSHR, 1u << 3); delay_ms(20);
    put(0x11); delay_ms(120);
    for (unsigned i = 0; i < sizeof tab / sizeof *tab; i++) put(tab[i]);
    pencere_xy(0, 0, LCD_W - 1, LCD_H - 1);
    pix(&sifir, LCD_W * LCD_H, 0);
    put(0x29);
}

void lcd_band(const band_t *b) {
    pencere_xy(0, b->y0, LCD_W - 1, b->y0 + b->h - 1);
    pix(b->px, (uint32_t)(LCD_W * b->h), 1);
}

void lcd_rect(int x, int y, int w, int h, const uint16_t *px, int stride) {
    if (w <= 0 || h <= 0) return;
    pencere_xy(x, y, x + w - 1, y + h - 1);
    wr(PC + BCR, 1u << 4);
    wr(PC + BSHR, 1u << 5);
    for (int r = 0; r < h; r++) {
        const uint16_t *p = px + r * stride;
        for (int c = 0; c < w; c++) {
            wr(PB + OUTDR, p[c]);
            wr(PC + BCR, 1u << 13);
            wr(PC + BCR, 1u << 13); // darbe genişliği
            wr(PC + BSHR, 1u << 13);
        }
    }
    wr(PC + BSHR, 1u << 4);
}
