// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef HW_W25Q_H
#define HW_W25Q_H
#include "../ui/ui.h"
#include <stdbool.h>
#include <stdint.h>

// Winbond W25Q64 (8 MiB) SPI1 (PA4=CS, PA5=SCK, PA6=MISO, PA7=MOSI)
// Her ekran görüntüsü 160 KB (40 x 4 KB sektör) slotta tam 320x240 RGB565 BMP olarak saklanır (48 adet).
#define W25Q_SS_SLOTS     48u
#define W25Q_SS_BASE      0x00010000u
#define W25Q_SS_STRIDE    0x00028000u // 160 KB
#define W25Q_SS_BMP_BYTES 153670u

bool w25q_init(void); // JEDEC ID doğrular (tüm uyumlu SPI NOR Flash çipleri)
uint8_t w25q_ss_count(void);
uint8_t w25q_ss_list(uint8_t out_slots[W25Q_SS_SLOTS]);
bool w25q_delete_slot(uint8_t slot);
void w25q_delete_all(void);
void w25q_read_bytes(uint32_t addr, uint8_t *buf, uint32_t len);
bool w25q_save_screenshot(const ui_t *u, uint32_t now_ms, uint16_t *band_px);
#endif
