// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef SETTINGS_H
#define SETTINGS_H
#include <stdbool.h>
#include <stdint.h>
#define SETTINGS_SIZE 16
enum { SPLASH_GOKTURK, SPLASH_WAVE, SPLASH_CUSTOM, SPLASH_N }; // CUSTOM: diskteki LOGO.jpg, yoksa GOKTURK
enum { VIEW_MAIN, VIEW_LIST, VIEW_GRAPH, VIEW_BIG, VIEW_N };   // ana ekran düzeni: Sade, Mod listeli, Grafik, Büyük ölçüm
enum { STYLE_CLASSIC, STYLE_MATERIAL, STYLE_N };               // çizim stili
typedef struct {
    uint8_t lang, theme, font; // LANG_*, THEME_*, FONT_*
    uint8_t brightness;        // 10..100, onar onar
    uint8_t off_min;           // 0 (kapalı), 5, 15, 30
    uint8_t start_last;        // 1: açılışta last_mode, 0: otomatik
    uint8_t buzzer;            // 0/1
    uint8_t last_mode;         // MD_*
    uint8_t splash;            // SPLASH_*
    uint8_t view;              // VIEW_*
    uint8_t wifi_en;           // 0/1: ESP32 Wi-Fi (Web/OTA/PC)
    uint8_t ble_en;            // 0/1: ESP32 BLE GATT (Mobil/Düşük güç)
    uint8_t res_code;          // 0/1: Direnç modunda 4-bant renk kodu (varsayılan 0: kapalı)
    uint8_t ahold_s;           // 1..5: Oto-Tut için değerin kararlı kalması gereken süre (sn)
    uint8_t style;             // STYLE_*: 0 Klasik, 1 Material (bayt 13 bit 4)
} settings_t;
void settings_default(settings_t *s); // 0,0,0, 70, 15, 1, 1, 0, 0, 0, 1, 1, 0, 1, 0
void settings_pack(const settings_t *s, uint8_t out[SETTINGS_SIZE]);
// Sürüm, CRC veya herhangi bir alan geçersizse s varsayılana döner ve false verir.
bool settings_unpack(settings_t *s, const uint8_t in[SETTINGS_SIZE]);
#endif
