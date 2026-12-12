// SPDX-License-Identifier: GPL-3.0-or-later
#include "../hw/diag.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint16_t a[320 * 240], c[320 * 240], k[320 * 240];
static void shot(const diag_t *d, uint16_t *o, int h) { for (int y = 0; y < 240; y += h) { band_t b = {o + y * 320, y, h}; diag_draw(d, &b); } }
#define DIFF(stmt) do { diag_t e = d; stmt; shot(&e, k, 24); assert(memcmp(a, k, sizeof a)); } while (0)
int main(void) {
    diag_t d = {0}; d.battery_mv = 3987; d.len = 12; d.pkt[0] = 0x5A; d.pkt[1] = 0xA5; d.packets = 41; d.seconds = 7;
    memset(a, 0xA5, sizeof a); memset(c, 0xA5, sizeof c); shot(&d, a, 24); shot(&d, c, 240); assert(!memcmp(a, c, sizeof a));
    for (int i = 0; i < 320 * 240; i++) assert(a[i] != 0xA5A5);
    for (int i = 0; i < 6; i++) { DIFF(e.keys = (uint8_t)(1 << i)); DIFF(e.seen = (uint8_t)(1 << i)); DIFF(e.keys = e.seen = (uint8_t)(1 << i)); }
    DIFF(e.pa8 = true); DIFF(e.battery_mv = 3988); DIFF(e.packets = 42); DIFF(e.seconds = 8); DIFF(e.len = 0); DIFF(e.pkt[11] = 1);
    d.battery_mv = 65535; d.packets = d.seconds = 4294967295u; d.len = 255; memset(d.pkt, 0xFF, 13); d.keys = d.seen = 255; shot(&d, a, 24); // uç değerler
    for (int y = 0; y < 240; y++) for (int x = 314; x < 320; x++) assert(a[y * 320 + x] == a[319]); // sağ kenara taşmaz
    puts("test_diag OK");
}
