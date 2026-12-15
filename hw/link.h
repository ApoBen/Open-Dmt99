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

void link_init(void);
bool link_poll(const ui_t *u, uint32_t now_ms, uint16_t *band_px, link_cmd_t *out);
uint8_t link_poll_pad(void); // Oyun modu: ESP32 BLE/LAN gamepad (0 ms non-blocking)
void link_reset_pad(void);
#endif
