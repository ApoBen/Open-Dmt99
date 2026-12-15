// SPDX-License-Identifier: GPL-3.0-or-later
// Dahili flash'ın son 4 KB sayfasında (0x0803F000) kalıcı ayar ve son mod kaydı.
// 0x6400 altındaki önyükleyiciye ve 0x30000 altındaki uygulamaya asla dokunmaz.
#ifndef STORE_H
#define STORE_H
#include "../ui/settings.h"
#include <stdbool.h>
bool store_load(settings_t *s);
bool store_save(const settings_t *s);
void store_flash_reset(void); // Flash denetleyicisini kilitli, temiz duruma getirir
#endif
