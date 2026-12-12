// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef POWER_H
#define POWER_H
#include <stdbool.h>
#include <stdint.h>
// PW_FULL: normal parlaklık, PW_DIM: kısık, PW_OFF: cihaz kapanmalı
typedef enum { PW_FULL, PW_DIM, PW_OFF } power_level_t;
typedef struct {
    bool key;          // bu adımda tuşa basıldı
    bool alert;        // canlı uç, gerilim veya kısa devre uyarısı ekranda
    bool charging;
    bool valid;        // value geçerli bir ölçüm
    uint8_t mode;      // ölçüm modu
    int32_t value;     // her değeri alabilir (INT32_MIN dahil)
    uint16_t dim_s;    // kaç saniye sonra kısılır, 0: hiç
    uint8_t off_min;   // kaç dakika sonra kapanır, 0: hiç
} power_in_t;
typedef struct {
    bool started;
    uint32_t t_active; // son etkinlik zamanı
    bool valid;        // son etkinlikteki durum
    uint8_t mode;
    int32_t ref;
} power_t;
// power_t ilk çağrıdan önce sıfırlanmıştır.
power_level_t power_step(power_t *p, const power_in_t *in, uint32_t now_ms);
#endif
