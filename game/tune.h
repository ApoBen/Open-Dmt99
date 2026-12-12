// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TUNE_H
#define TUNE_H
#include <stdbool.h>
#include <stdint.h>
typedef struct { uint16_t hz, ms; } note_t; // hz 0 = sus
typedef struct { const note_t *notes; int n, i; bool loop, started; uint32_t t; } tune_t;
void tune_start(tune_t *t, const note_t *notes, int n, bool loop);
uint16_t tune_step(tune_t *t, uint32_t now_ms); // çalınacak frekans, 0 = sessiz
#endif
