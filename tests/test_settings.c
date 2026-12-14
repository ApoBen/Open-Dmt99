// SPDX-License-Identifier: GPL-3.0-or-later
#include "../ui/beep.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static const settings_t def = {0, 0, 0, 70, 15, 1, 1, 0, 0, 0, 1, 1, 0, 1};
static void bad(const settings_t *s) {
    uint8_t b[SETTINGS_SIZE]; settings_t o = {1, 1, 1, 10, 5, 0, 0, 3, 1, 1, 0, 0, 1, 4};
    settings_pack(s, b);
    assert(!settings_unpack(&o, b) && !memcmp(&o, &def, sizeof o));
}
int main(void) {
    settings_t s, o; uint8_t b[SETTINGS_SIZE];
    settings_default(&s); assert(!memcmp(&s, &def, sizeof s));
    settings_t v = {1, 8, 1, 100, 30, 0, 0, 13, 2, 2, 0, 1, 1, 5};
    settings_pack(&v, b); assert(settings_unpack(&o, b) && !memcmp(&o, &v, sizeof v));
    for (int i = 0; i < SETTINGS_SIZE * 8; i++) { // her tek bit bozulması yakalanır
        b[i / 8] ^= 1 << i % 8; assert(!settings_unpack(&o, b) && !memcmp(&o, &def, sizeof o)); b[i / 8] ^= 1 << i % 8;
    }
    memset(b, 0xFF, sizeof b); assert(!settings_unpack(&o, b)); // silinmiş flash
    memset(b, 0, sizeof b); assert(!settings_unpack(&o, b));
    s = v; s.lang = 2; bad(&s);
    s = v; s.theme = 9; bad(&s);
    s = v; s.font = 2; bad(&s);
    s = v; s.brightness = 0; bad(&s);
    s = v; s.brightness = 75; bad(&s);
    s = v; s.brightness = 110; bad(&s);
    s = v; s.off_min = 7; bad(&s);
    s = v; s.start_last = 2; bad(&s);
    s = v; s.buzzer = 2; bad(&s);
    s = v; s.last_mode = 14; bad(&s);
    s = v; s.splash = 3; bad(&s);
    s = v; s.view = 3; bad(&s);
    s = v; s.wifi_en = 2; bad(&s);
    s = v; s.ble_en = 2; bad(&s);
    s = v; s.ahold_s = 6; bad(&s);
    s = def;
    assert(beep_on(&s, BEEP_SHORT, 0) && beep_on(&s, BEEP_SHORT, 59) && !beep_on(&s, BEEP_SHORT, 60));
    assert(!beep_on(&s, BEEP_SHORT, 119) && beep_on(&s, BEEP_SHORT, 120) && beep_on(&s, BEEP_SHORT, 179) && !beep_on(&s, BEEP_SHORT, 180));
    assert(beep_on(&s, BEEP_KEY, 29) && !beep_on(&s, BEEP_KEY, 30) && !beep_on(&s, BEEP_NONE, 0));
    s.buzzer = 0;
    for (int p = 0; p < 3; p++) for (uint32_t t = 0; t < 300; t++) assert(!beep_on(&s, p, t));
    puts("test_settings OK");
}
