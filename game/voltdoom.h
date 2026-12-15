// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef VOLTDOOM_H
#define VOLTDOOM_H
#include <stdbool.h>
#include <stdint.h>

// VOLT-DOOM: HIGH VOLTAGE (DMT-99 Band-Rendered 320x240 Edition)
// band_px: hw/main.c'nin mevcut 320*24 bant tamponu (0 B ek framebuffer RAM!)
// POWER tuşuna basılınca multimetreye temizce geri döner.
void voltdoom_run(uint16_t *band_px, bool sound_on);
#endif
