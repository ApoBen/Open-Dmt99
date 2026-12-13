// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef HW_LINK_H
#define HW_LINK_H
#include "../ui/ui.h"
#include <stdint.h>

// PA14 (TX) / PA13 (RX) üzerinden ESP32-C3 (GPIO1 RX / GPIO0 TX) 57600 baud bağlantısı
void link_init(void);
void link_poll(const ui_t *u, uint32_t now_ms, uint16_t *band_px);
#endif
