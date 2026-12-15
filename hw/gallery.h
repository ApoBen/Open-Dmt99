// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef HW_GALLERY_H
#define HW_GALLERY_H
#include "../ui/ui.h"
#include <stdint.h>

// Ayarlar -> Dosyalar: 0. satır Oyunlar klasörü (console_run), altında kayıtlı ekran görüntüleri
void gallery_run(const ui_t *u, uint16_t *band_px);

// V + POWER açılış kısayolu: ayrı Retro Oyun Konsolu (NES ROM'ları + VOLT-DOOM)
void console_run(const ui_t *u, uint16_t *band_px);
#endif
