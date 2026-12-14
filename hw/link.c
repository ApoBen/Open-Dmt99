// SPDX-License-Identifier: GPL-3.0-or-later
#include "link.h"
#include "hw.h"
#include "io.h"
#include "sys.h"
#include <stdbool.h>
#include <stdint.h>

// SysTick 18 MHz (144 MHz / 8): 57600 baud = 312.5 tick/bit
#define STK_CNTL  0xE000F008u
#define BIT_TICKS 312u
#define AFIO_PCFR1 0x40010004u

#define FL_BASE     0x40022000u
#define FL_KEYR     (*(volatile uint32_t *)(FL_BASE + 0x04u))
#define FL_STATR    (*(volatile uint32_t *)(FL_BASE + 0x0Cu))
#define FL_CTLR     (*(volatile uint32_t *)(FL_BASE + 0x10u))
#define FL_ADDR     (*(volatile uint32_t *)(FL_BASE + 0x14u))
#define FL_MODEKEYR (*(volatile uint32_t *)(FL_BASE + 0x24u))
#define APP_BASE    0x08006400u
#define APP_END     0x0803F000u
#define APP_MAX_SZ  (APP_END - APP_BASE)

static uint32_t t_last_tx;
static bool link_ready;
static uint8_t remote_pad;

static __attribute__((always_inline)) inline uint32_t stk_now(void) { return *(volatile uint32_t *)STK_CNTL; }

static __attribute__((always_inline)) inline void tx_byte_inline(uint8_t b) {
    uint32_t t = stk_now();
    // Start bit (0)
    *(volatile uint32_t *)(PA + BCR) = 1u << 14;
    while ((uint32_t)(stk_now() - t) < BIT_TICKS) {}
    t += BIT_TICKS;
    for (int i = 0; i < 8; i++) {
        if ((b >> i) & 1u) *(volatile uint32_t *)(PA + BSHR) = 1u << 14;
        else *(volatile uint32_t *)(PA + BCR) = 1u << 14;
        while ((uint32_t)(stk_now() - t) < BIT_TICKS) {}
        t += BIT_TICKS;
    }
    // Stop bit (1)
    *(volatile uint32_t *)(PA + BSHR) = 1u << 14;
    while ((uint32_t)(stk_now() - t) < BIT_TICKS) {}
}

static __attribute__((always_inline)) inline bool rx_byte_inline(uint8_t *out, uint32_t timeout_ticks) {
    uint32_t start = stk_now();
    // Start bit bekle (PA13 == 0)
    while (*(volatile uint32_t *)(PA + INDR) & (1u << 13)) {
        if ((uint32_t)(stk_now() - start) >= timeout_ticks) return false;
    }
    uint32_t t = stk_now() + (BIT_TICKS + BIT_TICKS / 2u);
    uint8_t b = 0;
    for (int i = 0; i < 8; i++) {
        while ((int32_t)(stk_now() - t) < 0) {}
        if (*(volatile uint32_t *)(PA + INDR) & (1u << 13)) b |= (uint8_t)(1u << i);
        t += BIT_TICKS;
    }
    // Stop bitin ortasını bekle
    while ((int32_t)(stk_now() - t) < 0) {}
    *out = b;
    return true;
}

static __attribute__((always_inline)) inline uint16_t crc16_update(uint16_t crc, uint8_t b) {
    crc ^= (uint16_t)b << 8;
    for (int i = 0; i < 8; i++) crc = (crc & 0x8000u) ? (uint16_t)((crc << 1) ^ 0x1021u) : (uint16_t)(crc << 1);
    return crc;
}

// RAM içinde çalışan (Flash silerken/yazarken Flash'a hiç erişmeyen) OTA yazıcı
static __attribute__((noinline, section(".ramfunc"))) void ota_run_ram(uint32_t total_size) {
    // Tüm kesmeleri kapat
    __asm__ volatile("csrci mstatus, 8");
    uint8_t pg[256];

    // ESP32'ye hazır (0xAA) bildir
    tx_byte_inline(0xAAu);

    uint32_t pages = (total_size + 255u) / 256u;
    uint32_t fails = 0;
    for (uint32_t p = 0; p < pages; ) {
        *(volatile uint32_t *)0x40003000u = 0xAAAAu; // IWDG besle

        // Sayfa isteği: 'R' + page_lo + page_hi
        tx_byte_inline(0x52u);
        tx_byte_inline((uint8_t)(p & 0xFFu));
        tx_byte_inline((uint8_t)((p >> 8) & 0xFFu));

        bool ok = true;
        uint16_t crc = 0xFFFFu;
        for (uint32_t i = 0; i < 256u; i++) {
            if (!rx_byte_inline(&pg[i], 1800000u)) { ok = false; break; } // 100 ms timeout
            crc = crc16_update(crc, pg[i]);
        }
        uint8_t c_lo = 0, c_hi = 0;
        if (ok) ok = rx_byte_inline(&c_lo, 1800000u) && rx_byte_inline(&c_hi, 1800000u);
        uint16_t want = (uint16_t)c_lo | ((uint16_t)c_hi << 8);
        if (!ok || crc != want) {
            tx_byte_inline(0xEEu); // NACK: aynı sayfayı tekrar iste
            if (++fails >= 50u) {
                // 5 sn cevapsız kalırsa kilitlenme: PC1 güç kilidini bırak ve kapan
                *(volatile uint32_t *)(PC + BCR) = 2u;
                for (;;) {}
            }
            continue;
        }
        fails = 0;

        // 4 KB standart silme (sayfa 4 KB sınırındaysa) + 16-bit standart PG (hw/store.c ile %100 kanıtlı)
        uint32_t addr = APP_BASE + p * 256u;
        if (FL_CTLR & 0x80u) { FL_KEYR = 0x45670123u; FL_KEYR = 0xCDEF89ABu; }
        for (uint32_t w = 0; w < 400000u && (FL_STATR & 1u); w++) {}
        if (p == 0u || (addr & 0xFFFu) == 0u) {
            FL_STATR = 0x34u;
            FL_CTLR = 2u; // PER (4 KB page erase; boot.bin 0x08002300'de biter, 0x08006000 güvenlidir)
            FL_ADDR = addr & ~0xFFFu;
            FL_CTLR = 2u | 0x40u; // PER | STRT
            for (uint32_t w = 0; w < 800000u && (FL_STATR & 1u); w++) {}
            FL_CTLR = 0u;
            FL_STATR = 0x20u;
        }
        FL_STATR = 0x34u;
        FL_CTLR = 1u; // PG (16-bit halfword program)
        for (uint32_t i = 0; i < 256u; i += 2u) {
            uint16_t hw = (uint16_t)pg[i] | ((uint16_t)pg[i + 1u] << 8);
            *(volatile uint16_t *)(addr + i) = hw;
            for (uint32_t w = 0; w < 400000u && (FL_STATR & 1u); w++) {}
        }
        FL_CTLR = 0u;
        FL_STATR = 0x20u;

        // Yazılan 256 baytı Flash'tan geri okuyup doğrula
        bool v_ok = true;
        for (uint32_t i = 0; i < 256u; i++) {
            if (*(volatile uint8_t *)(addr + i) != pg[i]) { v_ok = false; break; }
        }
        if (!v_ok) {
            tx_byte_inline(0xEEu);
            continue;
        }

        p++;
    }

    // Bitti (0x55) bildir ve PC1 güç kilidini hiç bırakmadan doğrudan yeni uygulamaya (0x00006400) zıpla
    tx_byte_inline(0x55u);
    uint32_t t0 = stk_now();
    while ((uint32_t)(stk_now() - t0) < 900000u) {} // 50 ms
    *(volatile uint32_t *)0x40003000u = 0xAAAAu;    // IWDG besle
    ((void (*)(void))0x00006400u)();
    for (;;) {}
}

void link_init(void) {
    // AFIO saati aç, SWJ_CFG = 100 (SWD kapat, PA13/PA14 normal GPIO olsun)
    wr(RCC_APB2, rd(RCC_APB2) | 1u | (1u << 2));
    wr(AFIO_PCFR1, (rd(AFIO_PCFR1) & ~(7u << 24)) | (4u << 24));
    // PA14 = TX (idle HIGH), PA13 = RX (pull-up input)
    wr(PA + BSHR, (1u << 14) | (1u << 13));
    pin_mode(PA, 14, M_OUT);
    pin_mode(PA, 13, M_PULL);
    link_ready = true;
}

// RLE ekran görüntüsü gönderici: her bant ui_draw() ile band_px'e çizilip
// [count(1..255), rgb565_lo, rgb565_hi] koşuları olarak 57600 baud ile akıtılır (0 B ek RAM!).
static void send_screenshot(const ui_t *u, uint32_t now_ms, uint16_t *band_px) {
    tx_byte_inline(0xAAu);
    tx_byte_inline(0x53u); // 'S' ACK
    for (int y = 0; y < LCD_H; y += BAND_H) {
        sys_feed();
        band_t b = {band_px, y, BAND_H};
        ui_draw(u, &b, now_ms);
        int total = LCD_W * BAND_H;
        for (int i = 0; i < total; ) {
            uint16_t px = band_px[i];
            int run = 1;
            while (i + run < total && run < 255 && band_px[i + run] == px) run++;
            tx_byte_inline((uint8_t)run);
            tx_byte_inline((uint8_t)(px & 0xFFu));
            tx_byte_inline((uint8_t)(px >> 8));
            i += run;
        }
    }
    tx_byte_inline(0x00u); // Bitiş işareti
}

bool link_poll(const ui_t *u, uint32_t now_ms, uint16_t *band_px, link_cmd_t *out) {
    if (!link_ready || now_ms - t_last_tx < 200u) return false;
    t_last_tx = now_ms;

    // 16 bayt telemetri çerçevesi:
    // [0..1] 0xD9 0x54 ('T')
    // [2] st, [3] mode, [4] unit, [5] decimals, [6] flags (hold|rel|hv|short), [7] battery
    // [8..11] value (int32 LE)
    // [12..13] reserved
    // [14..15] CRC-16 (LE)
    uint8_t f[16];
    f[0] = 0xD9u; f[1] = 0x54u;
    f[2] = (uint8_t)u->r.st;
    f[3] = u->r.mode;
    f[4] = u->r.unit;
    f[5] = u->r.decimals;
    f[6] = (uint8_t)((u->r.hold ? 1 : 0) | (u->rel_on ? 2 : 0) |
                     (ui_hv(u, now_ms) ? 4 : 0) | (ui_short(u, now_ms) ? 8 : 0) |
                     (u->ahold_st ? 16 : 0) | ((u->set.splash & 3u) << 5) |
                     (u->set.start_last ? 128 : 0));
    f[7] = u->battery;
    int32_t v = u->r.value;
    f[8]  = (uint8_t)(v & 0xFF);
    f[9]  = (uint8_t)((v >> 8) & 0xFF);
    f[10] = (uint8_t)((v >> 16) & 0xFF);
    f[11] = (uint8_t)((v >> 24) & 0xFF);
    uint8_t off_idx = u->set.off_min >= 30 ? 3 : u->set.off_min >= 15 ? 2 : u->set.off_min >= 5 ? 1 : 0;
    uint8_t br_step = (uint8_t)(u->set.brightness / 10u);
    if (br_step < 1) br_step = 1;
    if (br_step > 10) br_step = 10;
    f[12] = (uint8_t)((u->set.wifi_en ? 1 : 0) | (u->set.ble_en ? 2 : 0) |
                      (u->set.buzzer ? 4 : 0) | ((u->set.theme & 3u) << 3) |
                      ((u->set.lang & 1u) << 5) | ((u->set.font & 1u) << 6) |
                      ((u->set.view & 1u) << 7));
    f[13] = (uint8_t)((br_step & 0x0Fu) | ((off_idx & 3u) << 4) |
                      (((u->set.view >> 1) & 1u) << 6) | 0x80u);
    uint16_t crc = 0xFFFFu;
    for (int i = 0; i < 14; i++) crc = crc16_update(crc, f[i]);
    f[14] = (uint8_t)(crc & 0xFFu);
    f[15] = (uint8_t)(crc >> 8);

    for (int i = 0; i < 16; i++) tx_byte_inline(f[i]);

    // 12 ms boyunca ESP32'den komut bekle (Wi-Fi/BLE yoğunluğunda kaçmasın): [0xD9, CMD, arg(4B LE), crc16(2B LE)]
    uint8_t cmd[8];
    if (!rx_byte_inline(&cmd[0], 216000u) || cmd[0] != 0xD9u) return false; // 12 ms
    for (int i = 1; i < 8; i++) {
        if (!rx_byte_inline(&cmd[i], 36000u)) return false; // 2 ms/bayt
    }
    uint16_t hc = 0xFFFFu;
    for (int i = 0; i < 6; i++) hc = crc16_update(hc, cmd[i]);
    uint16_t got = (uint16_t)cmd[6] | ((uint16_t)cmd[7] << 8);
    if (hc != got) return false;
    if (cmd[1] == 0x53u) { // CMD_SS: ekran görüntüsü
        send_screenshot(u, now_ms, band_px);
        return false;
    }
    if (cmd[1] == 0x43u) { // CMD_CTRL: uzaktan kontrol (mod/tema/parlaklık/buzzer/wifi/hold/rel)
        tx_byte_inline(0xAAu);
        tx_byte_inline(0x43u);
        if (out) { out->key = cmd[2]; out->val = cmd[3]; }
        return true;
    }
    if (cmd[1] != 0x0Au) return false;
    uint32_t sz = (uint32_t)cmd[2] | ((uint32_t)cmd[3] << 8) |
                  ((uint32_t)cmd[4] << 16) | ((uint32_t)cmd[5] << 24);
    if (sz < 1024u || sz > APP_MAX_SZ) return false;

    ota_run_ram(sz);
    return false;
}

static uint32_t t_last_pad;

void link_reset_pad(void) { remote_pad = 0; t_last_pad = 0; }

uint8_t link_poll_pad(void) {
    if (!link_ready) return 0;
    uint32_t now = now_ms();
    if (now - t_last_pad < 30u) return remote_pad; // ~33 Hz senkron sorgu
    t_last_pad = now;
    // Bit-bang zamanlamasını USART1 kesmesinden koru ve 8 ms pencereyle ESP32 cevabını yakala
    __asm__ volatile("csrci mstatus, 8");
    tx_byte_inline(0xA6u);
    uint8_t h = 0, p = 0, inv = 0;
    if (rx_byte_inline(&h, 144000u) && h == 0xA5u &&
        rx_byte_inline(&p, 36000u) &&
        rx_byte_inline(&inv, 36000u) && (uint8_t)(p ^ inv) == 0xFFu) {
        remote_pad = p;
    }
    __asm__ volatile("csrsi mstatus, 8");
    return remote_pad;
}
