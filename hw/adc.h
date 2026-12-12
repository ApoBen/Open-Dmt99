// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef ADC_H
#define ADC_H
#include <stdint.h>
void adc_init(void);
uint16_t battery_mv(void);              // PC0, 1/2 bölücü; okunamazsa 0
uint8_t battery_percent(uint16_t mv);
#endif
