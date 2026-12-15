// SPDX-License-Identifier: GPL-3.0-or-later
#include "packet.h"
#include "../third_party/potat99/dmt99_asic.h"

static const uint8_t units[22] = {[6] = UN_V, [7] = UN_MV, [8] = UN_UA, [9] = UN_MA, [10] = UN_A, [11] = UN_OHM, [12] = UN_KOHM, [13] = UN_MOHM,
                                  [15] = UN_NF, [16] = UN_UF, [17] = UN_MF, [18] = UN_HZ, [19] = UN_KHZ, [20] = UN_MHZ, [21] = UN_C};
// 0x0e: diyot/süreklilik; boştaki kaydın " .0L V" göstermesinden çıkarıldı, cihazda doğrulanacak
static const uint8_t events[0x17] = {[0x09] = MD_NCV, [0x0a] = MD_CAP, [0x0b] = MD_RES, [0x0c] = MD_VDC, [0x0d] = MD_VAC, [0x0e] = MD_DIODE, [0x0f] = MD_FREQ, [0x10] = MD_ADC,
                                     [0x11] = MD_ADC, [0x12] = MD_TEMP, [0x13] = MD_LIVE, [0x15] = MD_AAC, [0x16] = MD_AAC};

uint8_t packet_mode(uint8_t id) { return id < sizeof events ? events[id] : MD_AUTO; }

// Otomatik modda çip modu bildirmez; birimden anlaşılır.
static uint8_t mode_of(const dmt99_rx *x) {
    bool ac = x->ac_dc_code == 1;
    switch (units[x->unit_code]) {
    case UN_V: case UN_MV: return ac ? MD_VAC : x->ac_dc_code == 2 ? MD_VDC : MD_DIODE;
    case UN_A: case UN_MA: case UN_UA: return ac ? MD_AAC : MD_ADC;
    case UN_OHM: case UN_KOHM: case UN_MOHM: return MD_RES;
    case UN_NF: case UN_UF: case UN_MF: return MD_CAP;
    case UN_HZ: case UN_KHZ: case UN_MHZ: return MD_FREQ;
    case UN_C: return MD_TEMP;
    default: return MD_AUTO;
    }
}

bool packet_read(const uint8_t *p, size_t n, uint8_t *mode, reading_t *r) {
    dmt99_rx x;
    if (!dmt99_parse_rx(p, n, &x)) return false;
    if (x.kind == DMT99_RX_EVENT) {
        if (x.event_id >= 0x09 && x.event_id < sizeof events) *mode = events[x.event_id]; // 0x03 tutma: modu değiştirmez
        return false;
    }
    reading_t o = {RD_OK, 0, 0, *mode, units[x.unit_code], true, false, *mode == MD_AUTO};
    if (*mode == MD_DIODE && o.unit >= UN_OHM && o.unit <= UN_MOHM) o.mode = MD_CONT;
    uint8_t level;
    if (dmt99_host_ui_status(&x, *mode == MD_NCV ? 0x09 : *mode == MD_LIVE ? 0x13 : 0, &level)) {
        o.value = level;
        o.unit = UN_NONE;
    } else if (*mode == MD_AUTO && (o.mode = mode_of(&x)) == MD_AUTO) {
        return false; // otomatik modda henüz bir şey algılanmadı
    } else if (x.numeric) {
        o.value = x.mantissa;
        o.decimals = x.decimal_after ? (uint8_t)(4 - x.decimal_after) : 0;
    } else {
        // Stok V2.4 (0x800bfec): sıcaklık ve mA AC/DC modlarında boş hane (17) '0' sayılır.
        bool blank_as_zero = *mode == MD_TEMP || *mode == MD_ADC || *mode == MD_AAC;
        if (blank_as_zero) {
            bool ok = true, any_digit = false;
            int32_t v = 0;
            for (int i = 0; i < 4; i++) {
                uint8_t s = x.symbols[i];
                if (s < 10) { any_digit = true; v = v * 10 + s; }
                else if (s == 17) v = v * 10;
                else { ok = false; break; }
            }
            if (ok && any_digit) {
                o.value = x.negative ? -v : v;
                o.decimals = x.decimal_after ? (uint8_t)(4 - x.decimal_after) : 0;
                *r = o;
                return true;
            }
        }
        bool ol = false, blank = true;
        for (int i = 0; i < 4; i++) {
            ol |= x.symbols[i] == 14;
            blank &= x.symbols[i] == 17 || x.symbols[i] == 16; // 14: L, 16: -, 17: boş
        }
        if (ol) o.st = RD_OL;
        else if (blank && o.mode == MD_CAP) o.st = RD_BUSY;
        else return false;
    }
    *r = o;
    return true;
}
