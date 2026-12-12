// SPDX-License-Identifier: GPL-3.0-or-later
// Yazmaç taklidi: GPIO BSHR/BCR çalışır, ekran hattına yazılanlar lcd[] içinde toplanır.
#define HOST
#include "../hw/hw.h"
#include "../hw/io.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint32_t reg[0x22000 / 4], waited;
static uint32_t lcd[400000]; static int nlcd; // bit 16: veri (1) / komut (0)
static int resets;
#define R(a) reg[((a) - 0x40000000u) / 4]
static void out(uint32_t port, uint32_t v) {
    uint32_t o = R(port + OUTDR); R(port + OUTDR) = v &= 0xFFFF;
    if (port == PC && !(o & 1u << 13) && (v & 1u << 13) && !(v & 1u << 4)) { assert(nlcd < 400000); lcd[nlcd++] = (v >> 5 & 1) << 16 | R(PB + OUTDR); }
    if (port == PC && (o & 8) && !(v & 8)) resets++;
}
void wr(uint32_t a, uint32_t v) {
    assert(a >= 0x40000000u && a < 0x40022000u && a % 4 == 0);
    for (uint32_t p = PA; p <= PC; p += 0x400) {
        if (a == p + BSHR) { out(p, (R(p + OUTDR) & ~(v >> 16)) | (v & 0xFFFF)); return; }
        if (a == p + BCR) { out(p, R(p + OUTDR) & ~v); return; }
        if (a == p + OUTDR) { out(p, v); return; }
    }
    R(a) = v;
}
#ifndef OWN_RD
uint32_t rd(uint32_t a) { return R(a); }
#endif
void delay_ms(uint32_t ms) { waited += ms; }
static inline uint32_t mode(uint32_t port, int pin) { return R(port + (pin < 8 ? CFGLR : CFGHR)) >> (pin & 7) * 4 & 15; }
