// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef THEME_H
#define THEME_H
#include <stdint.h>
typedef struct { uint16_t bg, pan, fg, dim, acc, line, warn, sf1, sf2, sf3; } theme_t;
enum { THEME_NAVY, THEME_PAPER, THEME_ORANGE, THEME_GREEN, THEME_OLED, THEME_CRIMSON, THEME_VIOLET, THEME_AMBER, THEME_MINT, THEME_N };
extern const theme_t themes[THEME_N];
#endif
