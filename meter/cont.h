// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef CONT_H
#define CONT_H
#include "../ui/ui.h"
typedef struct { bool on, want_off; uint32_t t_on, t_rx; } cont_t; // sıfırlanmış başlar
bool cont_feed(cont_t *c, const reading_t *r, uint32_t now_ms); // paket gelince; true = ses açık
bool cont_tick(cont_t *c, uint32_t now_ms);                     // paket yokken düzenli çağrılır
#endif
