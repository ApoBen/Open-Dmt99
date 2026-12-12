// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef PACKET_H
#define PACKET_H
#include "../ui/ui.h"
#include <stddef.h>
// Ölçüm çipinden gelen tam paketi ui_feed'in beklediği ölçüme çevirir.
// *mode: çipin son bildirdiği mod (başta MD_AUTO); mod paketleri bunu günceller.
// false: paket ölçüm taşımıyor (mod bildirimi, boş ekran veya bozuk veri), r değişmez.
uint8_t packet_mode(uint8_t id); // komut/olay kimliğinin modu
bool packet_read(const uint8_t *p, size_t n, uint8_t *mode, reading_t *r);
#endif
