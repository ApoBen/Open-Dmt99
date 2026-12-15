// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef HW_LINK_H
#define HW_LINK_H
#include "../ui/ui.h"
#include <stdint.h>

// PA14 (TX) / PA13 (RX) üzerinden ESP32-C3 (GPIO1 RX / GPIO0 TX) 57600 baud bağlantısı
typedef struct {
    uint8_t key; // 1=MODE, 2=THEME, 3=BRIGHT, 4=BUZZER, 5=WIFI, 6=HOLD/REL
    uint8_t val;
} link_cmd_t;

// Telemetri bayt 2: bit0-1 st, bit2-3 tema üst bitleri, bit4-6 Oto-Tut süresi (sn), bit7 stil
static inline uint8_t link_f2(uint8_t st, uint8_t theme, uint8_t ahold_s, uint8_t style) {
    return (uint8_t)((st & 3u) | (((theme >> 2) & 3u) << 2) | ((ahold_s & 7u) << 4) | ((style & 1u) << 7));
}

void link_init(void);
bool link_poll(const ui_t *u, uint32_t now_ms, uint16_t *band_px, link_cmd_t *out);
uint8_t link_poll_pad(void); // Oyun modu: ESP32 BLE/LAN gamepad (0 ms non-blocking)
void link_reset_pad(void);
#endif
