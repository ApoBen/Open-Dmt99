// SPDX-License-Identifier: GPL-3.0-or-later
#include "w25q.h"
#include "hw.h"
#include "io.h"
#include "sys.h"

#define SPI1_BASE 0x40013000u
#define SPI_CTLR1 (SPI1_BASE + 0x00u)
#define SPI_STATR (SPI1_BASE + 0x08u)
#define SPI_DATAR (SPI1_BASE + 0x0Cu)

#define META_MAGIC_V1 0xD9535331u // "D9SS1" (eski: sadece count)
#define META_MAGIC    0xD9535332u // "D9SS2" (48-bit slot bitmap)

static bool w25q_ok;

static inline void cs_lo(void) { wr(PA + BCR, 1u << 4); }
static inline void cs_hi(void) { wr(PA + BSHR, 1u << 4); }

static uint8_t spi_xfer(uint8_t b) {
    for (uint32_t w = 0; w < 200000u && !(rd(SPI_STATR) & 2u); w++) {}
    wr(SPI_DATAR, b);
    for (uint32_t w = 0; w < 200000u && !(rd(SPI_STATR) & 1u); w++) {}
    return (uint8_t)rd(SPI_DATAR);
}

static void w25q_wait(void) {
    cs_lo();
    spi_xfer(0x05u); // RDSR1
    for (uint32_t i = 0; i < 400000u; i++) {
        if (!(spi_xfer(0xFFu) & 1u)) break;
        if ((i & 0x3FFu) == 0) sys_feed();
    }
    cs_hi();
}

static void w25q_wren(void) {
    cs_lo();
    spi_xfer(0x06u);
    cs_hi();
}

static void w25q_read(uint32_t addr, uint8_t *buf, uint32_t len) {
    cs_lo();
    spi_xfer(0x03u);
    spi_xfer((uint8_t)(addr >> 16));
    spi_xfer((uint8_t)(addr >> 8));
    spi_xfer((uint8_t)addr);
    for (uint32_t i = 0; i < len; i++) buf[i] = spi_xfer(0xFFu);
    cs_hi();
}

static void w25q_erase_4k(uint32_t addr) {
    w25q_wren();
    cs_lo();
    spi_xfer(0x20u);
    spi_xfer((uint8_t)(addr >> 16));
    spi_xfer((uint8_t)(addr >> 8));
    spi_xfer((uint8_t)addr);
    cs_hi();
    w25q_wait();
}

static void w25q_prog_page(uint32_t addr, const uint8_t *buf, uint32_t len) {
    if (len == 0 || len > 256u) return;
    w25q_wren();
    cs_lo();
    spi_xfer(0x02u);
    spi_xfer((uint8_t)(addr >> 16));
    spi_xfer((uint8_t)(addr >> 8));
    spi_xfer((uint8_t)addr);
    for (uint32_t i = 0; i < len; i++) spi_xfer(buf[i]);
    cs_hi();
    w25q_wait();
}

bool w25q_init(void) {
    // GPIOA + SPI1 saatlerini aç
    wr(RCC_APB2, rd(RCC_APB2) | (1u << 2) | (1u << 12));
    cs_hi();
    wr(PA + BSHR, 1u << 6);  // MISO pull-up
    pin_mode(PA, 4, M_OUT);  // CS
    pin_mode(PA, 5, M_AF);   // SCK
    pin_mode(PA, 6, M_PULL); // MISO
    pin_mode(PA, 7, M_AF);   // MOSI
    // Master, SSM=1, SSI=1, BR=011 (PCLK2/16 = 9 MHz), SPE=1
    wr(SPI_CTLR1, (1u << 9) | (1u << 8) | (1u << 6) | (3u << 3) | (1u << 2));

    // Derin uykudaysa uyandır (0xAB Release Power-Down)
    cs_lo();
    spi_xfer(0xABu);
    cs_hi();
    delay_ms(2);

    cs_lo();
    spi_xfer(0x9Fu); // JEDEC ID
    uint8_t mfr = spi_xfer(0xFFu);
    uint8_t typ = spi_xfer(0xFFu);
    uint8_t cap = spi_xfer(0xFFu);
    cs_hi();
    // Winbond (0xEF), GigaDevice (0xC8), Zbit (0x5E), Puya (0x85), Boya (0x68), XMC (0x20), XTX (0x0B)...
    (void)typ;
    w25q_ok = (mfr != 0x00u && mfr != 0xFFu && cap >= 0x15u && cap <= 0x19u);
    return w25q_ok;
}

typedef struct {
    uint32_t magic;
    uint32_t count;
    uint32_t next_slot;
    uint32_t pad;
    uint64_t used_mask;
} ss_meta_t;

static void meta_save(const ss_meta_t *m) {
    w25q_erase_4k(0u);
    w25q_prog_page(0u, (const uint8_t *)m, sizeof *m);
}

static void meta_load(ss_meta_t *m) {
    w25q_read(0u, (uint8_t *)m, sizeof *m);
    if (m->magic == META_MAGIC_V1 && m->next_slot < W25Q_SS_SLOTS) {
        uint32_t c = m->count > W25Q_SS_SLOTS ? W25Q_SS_SLOTS : m->count;
        m->magic = META_MAGIC;
        m->pad = 0;
        m->used_mask = (c >= 48u) ? 0x0000FFFFFFFFFFFFULL : ((1ULL << c) - 1ULL);
        return;
    }
    if (m->magic != META_MAGIC || m->next_slot >= W25Q_SS_SLOTS) {
        m->magic = META_MAGIC;
        m->count = 0;
        m->next_slot = 0;
        m->pad = 0;
        m->used_mask = 0;
    }
    m->used_mask &= 0x0000FFFFFFFFFFFFULL;
}

void w25q_set_read(uint32_t off, uint8_t *buf, uint32_t len) { w25q_read_bytes(W25Q_SET_BASE + off, buf, len); }
void w25q_set_erase(void) { if (w25q_ok) w25q_erase_4k(W25Q_SET_BASE); }
void w25q_set_write(uint32_t off, const uint8_t *buf, uint32_t len) { if (w25q_ok) w25q_prog_page(W25Q_SET_BASE + off, buf, len); }

void w25q_read_bytes(uint32_t addr, uint8_t *buf, uint32_t len) {
    if (!w25q_ok) {
        for (uint32_t i = 0; i < len; i++) buf[i] = 0;
        return;
    }
    w25q_read(addr, buf, len);
}

uint8_t w25q_ss_list(uint8_t out_slots[W25Q_SS_SLOTS]) {
    if (!w25q_ok) return 0;
    ss_meta_t m;
    meta_load(&m);
    uint8_t n = 0;
    for (uint8_t i = 0; i < W25Q_SS_SLOTS; i++) {
        if (m.used_mask & (1ULL << i)) {
            if (out_slots) out_slots[n] = i;
            n++;
        }
    }
    return n;
}

uint8_t w25q_ss_count(void) {
    return w25q_ss_list(0);
}

bool w25q_delete_slot(uint8_t slot) {
    if (!w25q_ok || slot >= W25Q_SS_SLOTS) return false;
    ss_meta_t m;
    meta_load(&m);
    if (!(m.used_mask & (1ULL << slot))) return false;
    m.used_mask &= ~(1ULL << slot);
    uint32_t c = 0;
    for (uint8_t i = 0; i < W25Q_SS_SLOTS; i++) if (m.used_mask & (1ULL << i)) c++;
    m.count = c;
    meta_save(&m);
    return true;
}

void w25q_delete_all(void) {
    if (!w25q_ok) return;
    ss_meta_t m = {META_MAGIC, 0, 0, 0, 0};
    meta_save(&m);
}

bool w25q_save_screenshot(const ui_t *u, uint32_t now_ms, uint16_t *band_px) {
    if (!w25q_ok && !w25q_init()) return false;
    ss_meta_t m;
    meta_load(&m);
    // Önce boş bir slot ara; hepsi doluysa next_slot'un üzerine yaz
    uint32_t slot = m.next_slot;
    for (uint32_t i = 0; i < W25Q_SS_SLOTS; i++) {
        uint32_t cand = (m.next_slot + i) % W25Q_SS_SLOTS;
        if (!(m.used_mask & (1ULL << cand))) { slot = cand; break; }
    }
    uint32_t base = W25Q_SS_BASE + slot * W25Q_SS_STRIDE;

    // 38 x 4 KB = 155,648 B (> 153,670 B BMP)
    for (uint32_t s = 0; s < 38u; s++) {
        sys_feed();
        w25q_erase_4k(base + s * 4096u);
    }

    // 70-bayt 16-bit RGB565 BMP başlığı (320x240, top-down -240, BI_BITFIELDS)
    uint8_t pg[256];
    for (int i = 0; i < 70; i++) pg[i] = 0;
    pg[0] = 'B'; pg[1] = 'M';
    uint32_t fsz = W25Q_SS_BMP_BYTES;
    pg[2] = (uint8_t)fsz; pg[3] = (uint8_t)(fsz >> 8); pg[4] = (uint8_t)(fsz >> 16);
    pg[10] = 70;
    pg[14] = 40;
    pg[18] = (uint8_t)(LCD_W & 0xFF); pg[19] = (uint8_t)(LCD_W >> 8);
    int32_t nh = -LCD_H;
    pg[22] = (uint8_t)nh; pg[23] = (uint8_t)(nh >> 8); pg[24] = (uint8_t)(nh >> 16); pg[25] = (uint8_t)(nh >> 24);
    pg[26] = 1; pg[28] = 16; pg[30] = 3; // BI_BITFIELDS
    uint32_t isz = LCD_W * LCD_H * 2u;
    pg[34] = (uint8_t)isz; pg[35] = (uint8_t)(isz >> 8); pg[36] = (uint8_t)(isz >> 16);
    pg[55] = 0xF8; pg[58] = 0xE0; pg[59] = 0x07; pg[62] = 0x1F; // RGB565 masks

    uint32_t pg_len = 70u;
    uint32_t wr_off = 0u;

    for (int y = 0; y < LCD_H; y += BAND_H) {
        sys_feed();
        band_t b = {band_px, y, BAND_H};
        ui_draw(u, &b, now_ms);
        const uint8_t *src = (const uint8_t *)band_px;
        uint32_t rem = (uint32_t)(LCD_W * BAND_H * 2);
        uint32_t si = 0;
        while (si < rem) {
            uint32_t take = 256u - pg_len;
            if (take > rem - si) take = rem - si;
            for (uint32_t k = 0; k < take; k++) pg[pg_len + k] = src[si + k];
            pg_len += take;
            si += take;
            if (pg_len == 256u) {
                w25q_prog_page(base + wr_off, pg, 256u);
                wr_off += 256u;
                pg_len = 0;
            }
        }
    }
    if (pg_len > 0) {
        w25q_prog_page(base + wr_off, pg, pg_len);
    }

    m.used_mask |= (1ULL << slot);
    m.next_slot = (slot + 1u) % W25Q_SS_SLOTS;
    uint32_t c = 0;
    for (uint8_t i = 0; i < W25Q_SS_SLOTS; i++) if (m.used_mask & (1ULL << i)) c++;
    m.count = c;
    meta_save(&m);
    return true;
}

#define NES_META_MAGIC 0xD94E4553u // "D9NES"
typedef struct {
    uint32_t magic;
    w25q_nes_entry_t e[W25Q_NES_SLOTS];
} nes_meta_t;

static void nes_meta_load(nes_meta_t *nm) {
    w25q_read(W25Q_NES_META, (uint8_t *)nm, sizeof *nm);
    if (nm->magic != NES_META_MAGIC) {
        nm->magic = NES_META_MAGIC;
        for (uint32_t i = 0; i < W25Q_NES_SLOTS; i++) {
            nm->e[i].used = 0;
            nm->e[i].size = 0;
            for (int k = 0; k < 11; k++) nm->e[i].name[k] = ' ';
        }
    }
}

static void nes_meta_save(const nes_meta_t *nm) {
    w25q_erase_4k(W25Q_NES_META);
    w25q_prog_page(W25Q_NES_META, (const uint8_t *)nm, sizeof *nm);
}

void w25q_nes_load_table(w25q_nes_entry_t out[W25Q_NES_SLOTS]) {
    nes_meta_t nm;
    if (!w25q_ok) {
        for (uint32_t i = 0; i < W25Q_NES_SLOTS; i++) { out[i].used = 0; out[i].size = 0; }
        return;
    }
    nes_meta_load(&nm);
    for (uint32_t i = 0; i < W25Q_NES_SLOTS; i++) out[i] = nm.e[i];
}

int w25q_nes_alloc_slot(const char name11[11]) {
    if (!w25q_ok) return -1;
    nes_meta_t nm;
    nes_meta_load(&nm);
    // Aynı adlı dosya varsa üzerine yaz
    for (int i = 0; i < (int)W25Q_NES_SLOTS; i++) {
        if (nm.e[i].used) {
            bool eq = true;
            for (int k = 0; k < 11; k++) if (nm.e[i].name[k] != name11[k]) { eq = false; break; }
            if (eq) return i;
        }
    }
    for (int i = 0; i < (int)W25Q_NES_SLOTS; i++) {
        if (!nm.e[i].used) return i;
    }
    return -1;
}

void w25q_nes_erase_4k(uint8_t slot, uint32_t off) {
    if (!w25q_ok || slot >= W25Q_NES_SLOTS || off >= W25Q_NES_STRIDE) return;
    uint32_t base = W25Q_NES_BASE + (uint32_t)slot * W25Q_NES_STRIDE;
    sys_feed();
    w25q_erase_4k(base + (off & ~4095u));
}

void w25q_nes_write_page(uint8_t slot, uint32_t off, const uint8_t *buf, uint32_t len) {
    if (!w25q_ok || slot >= W25Q_NES_SLOTS || off >= W25Q_NES_STRIDE) return;
    uint32_t base = W25Q_NES_BASE + (uint32_t)slot * W25Q_NES_STRIDE;
    uint32_t pos = 0;
    while (pos < len && off + pos < W25Q_NES_STRIDE) {
        uint32_t chunk = 256u - ((off + pos) & 255u);
        if (chunk > len - pos) chunk = len - pos;
        w25q_prog_page(base + off + pos, buf + pos, chunk);
        pos += chunk;
    }
}

void w25q_nes_commit_slot(uint8_t slot, const char name11[11], uint32_t size) {
    if (!w25q_ok || slot >= W25Q_NES_SLOTS) return;
    if (size > W25Q_NES_MAX_BYTES) size = W25Q_NES_MAX_BYTES;
    nes_meta_t nm;
    nes_meta_load(&nm);
    for (int k = 0; k < 11; k++) nm.e[slot].name[k] = name11[k];
    nm.e[slot].used = 1;
    nm.e[slot].size = size;
    nes_meta_save(&nm);
}

bool w25q_nes_delete_slot(uint8_t slot) {
    if (!w25q_ok || slot >= W25Q_NES_SLOTS) return false;
    nes_meta_t nm;
    nes_meta_load(&nm);
    if (!nm.e[slot].used) return false;
    nm.e[slot].used = 0;
    nm.e[slot].size = 0;
    nes_meta_save(&nm);
    return true;
}
