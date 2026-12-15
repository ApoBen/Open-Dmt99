// SPDX-License-Identifier: GPL-3.0-or-later
#include "store.h"
#include <string.h>

#define STORE_ADDR  0x0803F000u
#define STORE_PAGE  4096u
#define STORE_SLOTS (STORE_PAGE / SETTINGS_SIZE)

_Static_assert(STORE_ADDR >= 0x08030000u, "store uygulama veya onyukleyici alanina dokunamaz");
_Static_assert(STORE_PAGE % SETTINGS_SIZE == 0, "slot boyutu sayfaya tam bolunmeli");

#ifdef HOST
uint8_t store_sim[STORE_PAGE];
uint32_t store_erases, store_writes;

static void flash_read(uint32_t off, uint8_t out[SETTINGS_SIZE]) {
    memcpy(out, store_sim + off, SETTINGS_SIZE);
}
void store_flash_reset(void) {}
static bool flash_erase(void) {
    memset(store_sim, 0xFF, STORE_PAGE);
    store_erases++;
    return true;
}
static bool flash_write(uint32_t off, const uint8_t in[SETTINGS_SIZE]) {
    for (uint32_t i = 0; i < SETTINGS_SIZE; i++) store_sim[off + i] &= in[i];
    store_writes++;
    return true;
}
#else
#include "io.h"
#include "sys.h"

#define FLASH_R  0x40022000u
enum { F_KEYR = 0x04, F_STATR = 0x0C, F_CTLR = 0x10, F_ADDR = 0x14 };

static bool flash_wait(void) {
    for (uint32_t i = 0; i < 400000u; i++) {
        if (!(rd(FLASH_R + F_STATR) & 1u)) return true;
    }
    return false;
}
static uint32_t irq_off(void) {
    uint32_t m;
    __asm__ volatile("csrrci %0, mstatus, 8" : "=r"(m));
    return m;
}
static void irq_restore(uint32_t m) {
    if (m & 8u) __asm__ volatile("csrsi mstatus, 8");
}
static void flash_unlock(void) {
    if (rd(FLASH_R + F_CTLR) & 0x80u) {
        wr(FLASH_R + F_KEYR, 0x45670123u);
        wr(FLASH_R + F_KEYR, 0xCDEF89ABu);
    }
}
static void flash_lock(void) {
    wr(FLASH_R + F_CTLR, 0x8080u); // LOCK + FLOCK, işlem bitleri sıfır
}
void store_flash_reset(void) { flash_lock(); } // önyükleyici kilidi açık bırakıp atlıyor
static void flash_read(uint32_t off, uint8_t out[SETTINGS_SIZE]) {
    const volatile uint8_t *p = (const volatile uint8_t *)(uintptr_t)(STORE_ADDR + off);
    for (uint32_t i = 0; i < SETTINGS_SIZE; i++) out[i] = p[i];
}
static bool flash_erase(void) {
    sys_feed();
    uint32_t m = irq_off();
    flash_unlock();
    bool ok = flash_wait();
    if (ok) {
        wr(FLASH_R + F_STATR, 0x34u); // eski bayrakları temizle
        wr(FLASH_R + F_CTLR, 2u); // yalnız PER: kalıntı bit (FTER/BER32/MER) silmeyi büyütmesin
        wr(FLASH_R + F_ADDR, STORE_ADDR);
        wr(FLASH_R + F_CTLR, rd(FLASH_R + F_CTLR) | 0x40u); // STRT
        ok = flash_wait();
        wr(FLASH_R + F_CTLR, rd(FLASH_R + F_CTLR) & ~2u);
        wr(FLASH_R + F_STATR, 0x20u); // EOP
    }
    flash_lock();
    irq_restore(m);
    sys_feed();
    return ok;
}
static bool flash_write(uint32_t off, const uint8_t in[SETTINGS_SIZE]) {
    if (off + SETTINGS_SIZE > STORE_PAGE) return false;
    sys_feed();
    uint32_t m = irq_off();
    flash_unlock();
    bool ok = flash_wait();
    if (ok) {
        wr(FLASH_R + F_STATR, 0x34u);
        wr(FLASH_R + F_CTLR, 1u); // yalnız PG
        for (uint32_t i = 0; i < SETTINGS_SIZE && ok; i += 2) {
            uint16_t hw = (uint16_t)(in[i] | ((uint16_t)in[i + 1] << 8));
            *(volatile uint16_t *)(uintptr_t)(STORE_ADDR + off + i) = hw;
            ok = flash_wait();
        }
        wr(FLASH_R + F_CTLR, rd(FLASH_R + F_CTLR) & ~1u);
        wr(FLASH_R + F_STATR, 0x20u);
    }
    flash_lock();
    irq_restore(m);
    sys_feed();
    return ok;
}
#endif

static bool is_erased(const uint8_t b[SETTINGS_SIZE]) {
    bool all_ff = true, all_ch32 = true;
    for (int i = 0; i < SETTINGS_SIZE; i++) {
        if (b[i] != 0xFF) all_ff = false;
        if (b[i] != ((i & 1) ? 0xE3 : 0x39)) all_ch32 = false; // CH32V303 silinmiş Flash: 0xE339E339
    }
    return all_ff || all_ch32;
}

bool store_load(settings_t *s) {
    uint8_t buf[SETTINGS_SIZE];
    settings_t tmp;
    bool found = false;
    for (uint32_t i = 0; i < STORE_SLOTS; i++) {
        flash_read(i * SETTINGS_SIZE, buf);
        if (is_erased(buf)) break;
        if (settings_unpack(&tmp, buf)) { *s = tmp; found = true; }
    }
    if (!found) settings_default(s);
    return found;
}

bool store_save(const settings_t *s) {
    uint8_t want[SETTINGS_SIZE], buf[SETTINGS_SIZE];
    settings_pack(s, want);
    uint32_t slot = STORE_SLOTS;
    int last_valid = -1;
    for (uint32_t i = 0; i < STORE_SLOTS; i++) {
        flash_read(i * SETTINGS_SIZE, buf);
        if (is_erased(buf)) { slot = i; break; }
        settings_t tmp;
        if (settings_unpack(&tmp, buf)) last_valid = (int)i;
    }
    if (last_valid >= 0) {
        flash_read((uint32_t)last_valid * SETTINGS_SIZE, buf);
        if (memcmp(buf, want, SETTINGS_SIZE) == 0) return true; // değişiklik yok, flash yıpranmasın
    }
    if (slot >= STORE_SLOTS) {
        if (!flash_erase()) return false;
        slot = 0;
    }
    return flash_write(slot * SETTINGS_SIZE, want);
}
