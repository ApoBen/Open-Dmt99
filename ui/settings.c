// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings.h"
#include "lang.h"
#include "theme.h"
#include "fonts.h"
#include "ui.h"

// CRC-16/CCITT-FALSE
static uint16_t crc16(const uint8_t *p, int n) {
    uint16_t c = 0xFFFF;
    while (n--) {
        c ^= (uint16_t)(*p++ << 8);
        for (int i = 0; i < 8; i++) c = (uint16_t)(c & 0x8000 ? c << 1 ^ 0x1021 : c << 1);
    }
    return c;
}

void settings_default(settings_t *s) {
    *s = (settings_t){0, 0, 0, 70, 15, 1, 1, 0, 0, 0, 1, 1, 0, 1, 0};
}

void settings_pack(const settings_t *s, uint8_t out[SETTINGS_SIZE]) {
    const uint8_t f[14] = {2, s->lang, s->theme, s->font, s->brightness, s->off_min, s->start_last, s->buzzer, s->last_mode, s->splash, s->view, s->wifi_en, s->ble_en, (uint8_t)(s->res_code | (s->ahold_s << 1) | (s->style << 4))};
    for (int i = 0; i < 14; i++) out[i] = f[i];
    uint16_t c = crc16(out, 14);
    out[14] = (uint8_t)c;
    out[15] = (uint8_t)(c >> 8);
}

bool settings_unpack(settings_t *s, const uint8_t in[SETTINGS_SIZE]) {
    settings_t t = {in[1], in[2], in[3], in[4], in[5], in[6], in[7], in[8], in[9], in[10], in[11], in[12], (uint8_t)(in[13] & 1u), (uint8_t)((in[13] >> 1) & 7u ? (in[13] >> 1) & 7u : 1), (uint8_t)(in[13] >> 4)};
    bool ok = in[0] == 2 && crc16(in, 14) == (uint16_t)(in[14] | in[15] << 8)
        && t.lang < LANG_N && t.theme < THEME_N && t.font < FONT_N
        && t.brightness >= 10 && t.brightness <= 100 && t.brightness % 10 == 0
        && (t.off_min == 0 || t.off_min == 5 || t.off_min == 15 || t.off_min == 30)
        && t.start_last <= 1 && t.buzzer <= 1 && t.last_mode < MD_N && t.splash < SPLASH_N && t.view < VIEW_N
        && t.wifi_en <= 1 && t.ble_en <= 1 && t.res_code <= 1 && t.ahold_s <= 5 && t.style < STYLE_N;
    if (ok) *s = t;
    else settings_default(s);
    return ok;
}
