// SPDX-License-Identifier: GPL-3.0-or-later
#include "theme.h"
#define C(h) (uint16_t)(((h) >> 8 & 0xF800) | ((h) >> 5 & 0x07E0) | ((h) >> 3 & 0x001F))
// zemin, panel, yazı, ikincil yazı, vurgu, çizgi, uyarı
const theme_t themes[THEME_N] = {
    [THEME_NAVY] = {C(0x000c28), C(0x001c48), C(0xf8fcf8), C(0x98b0d8), C(0x58c8f8), C(0x183060), C(0xff5a4f)},
    [THEME_PAPER] = {C(0xf8f8f0), C(0xe0e0d8), C(0x15181a), C(0x5d646a), C(0x0b5f8a), C(0xc0c0b8), C(0xc62318)},
    [THEME_ORANGE] = {C(0x000000), C(0x201408), C(0xff7a00), C(0xb86820), C(0xffc080), C(0x402810), C(0xff4040)},
    [THEME_GREEN] = {C(0x000000), C(0x082010), C(0x38e878), C(0x28a058), C(0xb0f8c8), C(0x104020), C(0xff5a4f)},
};
