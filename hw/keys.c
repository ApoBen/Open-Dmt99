// SPDX-License-Identifier: GPL-3.0-or-later
#include "hw.h"
#include "io.h"

void keys_init(void) {
    wr(RCC_APB2, rd(RCC_APB2) | 1u << 4);
    wr(PC + BSHR, 0x1F04);                       // PC2, PC8..PC12: önce yüksek (pull-up)
    pin_mode(PC, 2, M_PULL);
    for (int i = 8; i <= 12; i++) pin_mode(PC, i, M_PULL);
}

// Basılı tuş 0 okunur; sonuç 1 = basılı
uint8_t keys_raw(void) {
    uint32_t v = ~rd(PC + INDR);
    return (uint8_t)((v >> 8 & 0x1F) | (v >> 2 & 1) << 5);
}

uint8_t keys_step(keys_t *k, uint8_t raw, uint32_t now) {
    if (raw != k->raw) { k->raw = raw; k->t_raw = now; }
    if (now - k->t_raw < 20 || raw == k->down) return 0; // henüz oturmadı / değişmedi
    uint8_t yeni = raw & (uint8_t)~k->down;
    k->down = raw;
    k->t_down = now;
    return yeni;
}

uint32_t keys_held(const keys_t *k, uint32_t now) {
    return (k->down && (int32_t)(now - k->t_down) > 0) ? (now - k->t_down) : 0;
}
