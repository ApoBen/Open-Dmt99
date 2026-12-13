// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef SMART_H
#define SMART_H
#include "../ui/ui.h"
typedef struct {
    bool have, doubtful;      // doubtful: ekranda "şüpheli" işareti
    uint8_t mode, cand, last; // kabul edilen, aday (MD_N = yok) ve son gelen mod
    bool have_ohm;
    int64_t ohm4;             // son direnç, 1/10000 ohm
    uint32_t t_flip, t_doubt;
    bool flipped;
} smart_t; // sıfırlanmış başlar
// true: *out gösterilmeli (in'in aynısıdır, sayı asla değiştirilmez)
bool smart_feed(smart_t *s, const reading_t *in, uint32_t now_ms, reading_t *out);
#endif
