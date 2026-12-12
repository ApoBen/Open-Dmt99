// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef BEEP_H
#define BEEP_H
#include "settings.h"
enum { BEEP_NONE, BEEP_KEY, BEEP_SHORT };
// Desen başladıktan elapsed_ms sonra buzzer ötmeli mi? KEY: 0-29 ms. SHORT: 0-59 ve 120-179 ms.
bool beep_on(const settings_t *s, int pattern, uint32_t elapsed_ms);
#endif
