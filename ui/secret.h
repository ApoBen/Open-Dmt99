// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef SECRET_H
#define SECRET_H
#include "ui.h"
typedef struct { uint8_t pos; uint32_t t; } secret_t; // sıfırlanmış başlar
// Yukarı yukarı aşağı aşağı sol sağ sol sağ OK tamamlanınca bir kez true.
bool secret_step(secret_t *s, int key, uint32_t now_ms);
#endif
