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

// W25Q64 üst bölgesi: 8 adet NES (.nes) ROM yuvası (her biri 48 KB, telifsiz kullanıcı ROM'ları)
#define W25Q_NES_SLOTS     8u
#define W25Q_NES_META      0x0079F000u
#define W25Q_NES_BASE      0x007A0000u
#define W25Q_NES_STRIDE    0x0000C000u // 48 KB
#define W25Q_NES_MAX_BYTES 45056u      // 44 KB (CH32V303 dahili XIP ROM yuvası: 0x08034000..0x0803EFFF)

// Ayarlar (store.c): 4 KB sektör, ekran görüntüleri ile NES meta arasındaki boşlukta
#define W25Q_SET_BASE      0x0079E000u

typedef struct {
    char name[11]; // 8.3 FAT adı (örn. "MARIO   NES")
    uint8_t used;
    uint32_t size;
} w25q_nes_entry_t;

bool w25q_init(void); // JEDEC ID doğrular (tüm uyumlu SPI NOR Flash çipleri)
uint8_t w25q_ss_count(void);
uint8_t w25q_ss_list(uint8_t out_slots[W25Q_SS_SLOTS]);
bool w25q_delete_slot(uint8_t slot);
void w25q_delete_all(void);
void w25q_read_bytes(uint32_t addr, uint8_t *buf, uint32_t len);
void w25q_set_read(uint32_t off, uint8_t *buf, uint32_t len);
void w25q_set_erase(void);
void w25q_set_write(uint32_t off, const uint8_t *buf, uint32_t len); // 256 B sayfa sınırını aşmamalı
bool w25q_save_screenshot(const ui_t *u, uint32_t now_ms, uint16_t *band_px);

// NES ROM yönetimi (W25Q64)
void w25q_nes_load_table(w25q_nes_entry_t out[W25Q_NES_SLOTS]);
int  w25q_nes_alloc_slot(const char name11[11]); // var olanı veya boş slotu döner, yer yoksa -1
void w25q_nes_erase_4k(uint8_t slot, uint32_t off);
void w25q_nes_write_page(uint8_t slot, uint32_t off, const uint8_t *buf, uint32_t len);
void w25q_nes_commit_slot(uint8_t slot, const char name11[11], uint32_t size);
bool w25q_nes_delete_slot(uint8_t slot);
#endif
