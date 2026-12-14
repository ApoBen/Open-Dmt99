// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef HW_GALLERY_H
#define HW_GALLERY_H
#include "../ui/ui.h"
#include <stdint.h>

// W25Q64 üzerindeki kayıtlı .BMP ekran görüntüleri için cihaz içi Dosya Yöneticisi & Galeri
void gallery_run(const ui_t *u, uint16_t *band_px);
#endif
