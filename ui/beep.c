// SPDX-License-Identifier: GPL-3.0-or-later
#include "beep.h"

bool beep_on(const settings_t *s, int pattern, uint32_t ms) {
    if (!s->buzzer) return false;
    if (pattern == BEEP_KEY) return ms < 30;
    if (pattern == BEEP_SHORT) return ms < 60 || (ms >= 120 && ms < 180);
    return false;
}
