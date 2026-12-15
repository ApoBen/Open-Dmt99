#include <string.h>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "../meter/packet.c"
#include "../third_party/potat99/dmt99_asic.c"
#include "packets.h"
#include <assert.h>
#include <stdio.h>
// Kaydın ilk ölçüm paketi; mod paketleri mode'a işler.
static reading_t first(const char *name, uint8_t mode) {
    reading_t r = {RD_NONE, 0, 0, 0, 0, false, false, false};
    for (size_t i = 0; i < sizeof packets / sizeof *packets; i++)
        if (!strcmp(packets[i].name, name) && packet_read(packets[i].b, packets[i].n, &mode, &r)) return r;
    return r;
}
static void is(const char *name, int32_t v, int dec, int unit, int mode) {
    reading_t r = first(name, MD_AUTO);
    assert(r.st == RD_OK && r.value == v && r.decimals == dec && r.unit == unit && r.mode == mode && r.automode);
}
int main(void) {
    is("resistance_1kohm", 1000, 3, UN_KOHM, MD_RES); is("resistance_10kohm", 997, 2, UN_KOHM, MD_RES); is("resistance_100kohm", 998, 1, UN_KOHM, MD_RES);
    is("resistance_1Mohm", 996, 3, UN_MOHM, MD_RES); is("resistance_10Mohm", 997, 2, UN_MOHM, MD_RES);
    is("dc_voltage_open", -3, 3, UN_V, MD_VDC); is("ac_voltage_open", 272, 3, UN_V, MD_VAC); is("frequency_open", 5007, 2, UN_HZ, MD_FREQ);
    is("current_ac_a_open", 1, 3, UN_A, MD_AAC); is("current_ac_ma_open", 3, 0, UN_UA, MD_AAC); is("current_dc_a_open", 0, 3, UN_A, MD_ADC);
    is("temperature_C_open", 32, 0, UN_C, MD_TEMP); is("capacitance_open", 14, 3, UN_NF, MD_CAP);
    assert(first("resistance_open", MD_AUTO).st == RD_OL && first("continuity_open", MD_CONT).st == RD_OL);
    assert(first("cable_wave_icon_idle", MD_AUTO).st == RD_NONE); // algılama yokken sayı gösterilmez
    reading_t r = first("live_cable_only_idle", MD_LIVE); assert(r.st == RD_OK && r.value == 0 && r.mode == MD_LIVE && r.unit == UN_NONE);
    r = first("mode_transition", MD_AUTO); assert(r.mode == MD_VDC && r.st == RD_OK && !r.automode); // 0x0c bildirimi, sonra boş ekran atlanır
    uint8_t m = MD_AUTO, b[13] = {0x5a, 0xa5}; // her bayt ve uzunlukta bellek güvenli
    for (int i = 0; i < 13 * 256; i++) { b[i / 256] = (uint8_t)i; for (size_t n = 0; n <= 13; n++) packet_read(b, n, &m, &r); if (i % 256 == 255) b[i / 256] = i / 256 == 0 ? 0x5a : i / 256 == 1 ? 0xa5 : 0; assert(m < MD_N); }
    for (int i = 0; i < 4; i++) b[2 + i] = 0;
    b[6] = b[7] = b[8] = 0; m = MD_CAP; assert(packet_read(b, 12, &m, &r) && r.st == RD_BUSY); // kondansatörde boş ekran: ölçülüyor
    { uint8_t m = packet_mode(0x0E); reading_t r; assert(m == MD_DIODE); for (unsigned i = 0; i < sizeof packets / sizeof *packets; i++) { if (!strcmp(packets[i].name, "continuity_open")) assert(packet_read(packets[i].b, packets[i].n, &m, &r) && r.mode == MD_DIODE && r.st == RD_OL && !r.automode); if (!strcmp(packets[i].name, "resistance_1kohm") && packet_read(packets[i].b, packets[i].n, &m, &r)) assert(r.mode == MD_CONT); } }
    // Stok V2.4 kuralı: TEMP / mA AC-DC modlarında boş hane (17) '0' sayılır
    { uint8_t p[12] = {0x5a, 0xa5, 0x00, 0x0a, 0x00, 0x00, 0x00, 0x00, 0x20, 0, 0, 0}; // d0=0x0a('1'), d1..d3=0x00(boş), unit=°C
      uint8_t m = MD_TEMP; reading_t r; assert(packet_read(p, 12, &m, &r) && r.st == RD_OK && r.value == 1000 && r.unit == UN_C); }
    puts("test_packet OK");
}
