// SPDX-License-Identifier: GPL-3.0-or-later
// Salt-okunur FAT16 USB Mass Storage (DMT99_SS): W25Q64'teki SHOT_001.BMP..SHOT_048.BMP
// ekran görüntülerini doğrudan PC'ye flash disk olarak açar (~750 B RAM).

#include "usb_disk.h"
#include "io.h"
#include "w25q.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define USB_BASE        0x50000000u
#define U_BASE_CTRL     (*(volatile uint8_t  *)(USB_BASE + 0x00u))
#define U_UDEV_CTRL     (*(volatile uint8_t  *)(USB_BASE + 0x01u))
#define U_INT_EN        (*(volatile uint8_t  *)(USB_BASE + 0x02u))
#define U_DEV_ADDR      (*(volatile uint8_t  *)(USB_BASE + 0x03u))
#define U_INT_FG        (*(volatile uint8_t  *)(USB_BASE + 0x06u))
#define U_INT_ST        (*(volatile uint8_t  *)(USB_BASE + 0x07u))
#define U_RX_LEN        (*(volatile uint16_t *)(USB_BASE + 0x08u))
#define U_UEP2_3_MOD    (*(volatile uint8_t  *)(USB_BASE + 0x0Du))
#define U_UEP0_DMA      (*(volatile uint32_t *)(USB_BASE + 0x10u))
#define U_UEP2_DMA      (*(volatile uint32_t *)(USB_BASE + 0x18u))
#define U_UEP3_DMA      (*(volatile uint32_t *)(USB_BASE + 0x1Cu))
#define U_UEP0_TX_LEN   (*(volatile uint16_t *)(USB_BASE + 0x30u))
#define U_UEP0_TX_CTRL  (*(volatile uint8_t  *)(USB_BASE + 0x32u))
#define U_UEP0_RX_CTRL  (*(volatile uint8_t  *)(USB_BASE + 0x33u))
#define U_UEP2_TX_LEN   (*(volatile uint16_t *)(USB_BASE + 0x38u))
#define U_UEP2_TX_CTRL  (*(volatile uint8_t  *)(USB_BASE + 0x3Au))
#define U_UEP3_RX_CTRL  (*(volatile uint8_t  *)(USB_BASE + 0x3Fu))

// 10 MiB gerçek FAT16 (>= 4085 küme şartı!): 2 KB küme (4 sektör/küme), 5110 küme
// 1 boot + 20 FAT + 16 root = LBA 37 veri başlangıcı
#define DISK_SECTORS    20480u
#define CLUST_SECS      4u
#define FAT_START_LBA   1u
#define FAT_SECTORS     20u
#define ROOT_START_LBA  21u
#define ROOT_SECTORS    16u
#define DATA_START_LBA  37u
#define CLUST_PER_SHOT  76u   // 76 * 2 KB = 155,648 B >= 153,670 B BMP
#define NES_CLUST_BASE  3650u // 2 + 48 * 76
#define CLUST_PER_NES   24u   // 24 * 2 KB = 48 KB >= 44 KB NES ROM

static __attribute__((aligned(4))) uint8_t ep0_buf[64];
static __attribute__((aligned(4))) uint8_t ep2_buf[64];
static __attribute__((aligned(4))) uint8_t ep3_buf[64];
static uint8_t tx_scratch[512];

static const uint8_t *ep0_ptr;
static uint16_t ep0_rem;
static uint8_t  setup_req, setup_type, pending_addr, dev_cfg;

enum { BOT_CBW = 0, BOT_DATA_IN, BOT_DATA_OUT, BOT_CSW };
static uint8_t  bot_state, csw_status, sense_key, sense_asc, ss_count;
static uint8_t  ss_slots[W25Q_SS_SLOTS];
static w25q_nes_entry_t nes_tbl[W25Q_NES_SLOTS];
#define SS_FAT_DATE ((uint16_t)(((2001u - 1980u) << 9) | (5u << 5) | 20u)) // 0x2AB4
static uint8_t  nes_map[W25Q_NES_SLOTS], nes_cnt;
static int8_t   nes_wr_slot;
static uint32_t nes_wr_base_lba;
static uint32_t cbw_tag, cbw_data_len, tx_rem, cur_lba, cur_cnt, wr_pos;
static const uint8_t *tx_ptr;
static bool running;

static const uint8_t dev_desc[18] = {
    18, 1, 0x00, 0x02, 0, 0, 0, 64,
    0x86, 0x1A, 0x9A, 0xD0, 0x00, 0x01, 1, 2, 3, 1
};

static const uint8_t cfg_desc[32] = {
    9, 2, 32, 0, 1, 1, 0, 0x80, 100,
    9, 4, 0, 0, 2, 0x08, 0x06, 0x50, 0,
    7, 5, 0x82, 2, 64, 0, 0,
    7, 5, 0x03, 2, 64, 0, 0
};

static const uint8_t str_lang[4] = { 4, 3, 0x09, 0x04 };
static const uint8_t str_mfg[22] = { 22, 3, 'O',0,'p',0,'e',0,'n',0,'-',0,'D',0,'M',0,'T',0,'9',0,'9',0 };
static const uint8_t str_prod[22] = { 22, 3, 'O',0,'P',0,'E',0,'N',0,'-',0,'D',0,'M',0,'T',0,'9',0,'9',0 };
static const uint8_t str_ser[18] = { 18, 3, 'D',0,'9',0,'9',0,'U',0,'S',0,'B',0,'0',0,'1',0 };

static const uint8_t boot_sec_hdr[62] = {
    0xEB, 0x3C, 0x90,
    'O','P','E','N','D','M','T','9',
    0x00, 0x02, // 512 B/sector
    CLUST_SECS, // 4 sectors/cluster (2 KB)
    0x01, 0x00, // 1 reserved
    0x01,       // 1 FAT
    0x00, 0x01, // 256 root entries
    (uint8_t)DISK_SECTORS, (uint8_t)(DISK_SECTORS >> 8),
    0xF8,
    FAT_SECTORS, 0x00,
    0x20, 0x00,
    0x01, 0x00,
    0,0,0,0, 0,0,0,0,
    0x80, 0, 0x29,
    0x99, 0x53, 0x53, 0x20,
    'O','P','E','N','-','D','M','T','9','9',' ',
    'F','A','T','1','6',' ',' ',' '
};

static void build_sector(uint32_t lba, uint8_t out[512]) {
    memset(out, 0, 512);
    if (lba == 0) {
        memcpy(out, boot_sec_hdr, sizeof boot_sec_hdr);
        out[510] = 0x55; out[511] = 0xAA;
        return;
    }
    if (lba >= FAT_START_LBA && lba < ROOT_START_LBA) {
        uint32_t base_c = (lba - FAT_START_LBA) * 256u;
        for (uint32_t i = 0; i < 256u; i++) {
            uint32_t c = base_c + i;
            uint16_t val = 0;
            if (c == 0) val = 0xFFF8u;
            else if (c == 1) val = 0xFFFFu;
            else if (c >= 2u && c < NES_CLUST_BASE) {
                uint32_t idx = (c - 2u) / CLUST_PER_SHOT;
                uint32_t off = (c - 2u) % CLUST_PER_SHOT;
                if (idx < ss_count && ss_slots[idx] != 0xFFu) {
                    val = (off + 1u < CLUST_PER_SHOT) ? (uint16_t)(c + 1u) : 0xFFFFu;
                }
            } else if (c >= NES_CLUST_BASE && c < NES_CLUST_BASE + W25Q_NES_SLOTS * CLUST_PER_NES) {
                uint32_t nidx = (c - NES_CLUST_BASE) / CLUST_PER_NES;
                uint32_t noff = (c - NES_CLUST_BASE) % CLUST_PER_NES;
                if (nidx < nes_cnt && nes_map[nidx] != 0xFFu) {
                    uint32_t sz = nes_tbl[nes_map[nidx]].size;
                    uint32_t need = (sz + 2047u) / 2048u;
                    if (need == 0) need = 1;
                    if (noff < need) val = (noff + 1u < need) ? (uint16_t)(c + 1u) : 0xFFFFu;
                }
            }
            out[i * 2] = (uint8_t)val;
            out[i * 2 + 1] = (uint8_t)(val >> 8);
        }
        return;
    }
    if (lba >= ROOT_START_LBA && lba < DATA_START_LBA) {
        uint32_t base_e = (lba - ROOT_START_LBA) * 16u;
        for (uint32_t i = 0; i < 16u; i++) {
            uint32_t e = base_e + i;
            uint8_t *d = out + i * 32u;
            if (e == 0) {
                memcpy(d, "OPEN-DMT99 ", 11);
                d[11] = 0x08; // Volume Label
            } else if (e >= 1u && e <= ss_count) {
                uint32_t idx = e - 1u;
                uint8_t slot = ss_slots[idx];
                if (slot == 0xFFu) {
                    d[0] = 0xE5; // Silindi
                } else {
                    uint32_t num = (uint32_t)slot + 1u;
                    memcpy(d, "SHOT_000BMP", 11);
                    d[5] = (uint8_t)('0' + (num / 100u) % 10u);
                    d[6] = (uint8_t)('0' + (num / 10u) % 10u);
                    d[7] = (uint8_t)('0' + num % 10u);
                    d[11] = 0x00; // Silinebilir
                    // Tarih 20.05.2001 (cihazda saat yok; 0 = 1980 görünüyordu): oluşturma, erişim, değiştirme
                    d[16] = d[18] = d[24] = (uint8_t)SS_FAT_DATE;
                    d[17] = d[19] = d[25] = (uint8_t)(SS_FAT_DATE >> 8);
                    uint16_t cl = (uint16_t)(2u + idx * CLUST_PER_SHOT);
                    d[26] = (uint8_t)cl; d[27] = (uint8_t)(cl >> 8);
                    uint32_t sz = W25Q_SS_BMP_BYTES;
                    d[28] = (uint8_t)sz; d[29] = (uint8_t)(sz >> 8);
                    d[30] = (uint8_t)(sz >> 16); d[31] = (uint8_t)(sz >> 24);
                }
            } else if (e > ss_count && e <= (uint32_t)ss_count + nes_cnt) {
                uint32_t nidx = e - 1u - ss_count;
                uint8_t nslot = nes_map[nidx];
                if (nslot == 0xFFu) {
                    d[0] = 0xE5;
                } else {
                    memcpy(d, nes_tbl[nslot].name, 11);
                    d[11] = 0x00;
                    uint16_t cl = (uint16_t)(NES_CLUST_BASE + nidx * CLUST_PER_NES);
                    d[26] = (uint8_t)cl; d[27] = (uint8_t)(cl >> 8);
                    uint32_t sz = nes_tbl[nslot].size;
                    d[28] = (uint8_t)sz; d[29] = (uint8_t)(sz >> 8);
                    d[30] = (uint8_t)(sz >> 16); d[31] = (uint8_t)(sz >> 24);
                }
            }
        }
        return;
    }
    if (lba >= DATA_START_LBA) {
        uint32_t rel = lba - DATA_START_LBA;
        uint32_t c = (rel / CLUST_SECS) + 2u;
        uint32_t sec_in_c = rel % CLUST_SECS;
        if (c >= 2u && c < NES_CLUST_BASE) {
            uint32_t idx = (c - 2u) / CLUST_PER_SHOT;
            uint32_t c_in_shot = (c - 2u) % CLUST_PER_SHOT;
            if (idx < ss_count && ss_slots[idx] != 0xFFu) {
                uint32_t off = c_in_shot * (CLUST_SECS * 512u) + sec_in_c * 512u;
                w25q_read_bytes(W25Q_SS_BASE + (uint32_t)ss_slots[idx] * W25Q_SS_STRIDE + off, out, 512u);
            }
        } else if (c >= NES_CLUST_BASE && c < NES_CLUST_BASE + W25Q_NES_SLOTS * CLUST_PER_NES) {
            uint32_t nidx = (c - NES_CLUST_BASE) / CLUST_PER_NES;
            uint32_t c_in_nes = (c - NES_CLUST_BASE) % CLUST_PER_NES;
            if (nidx < nes_cnt && nes_map[nidx] != 0xFFu) {
                uint32_t off = c_in_nes * (CLUST_SECS * 512u) + sec_in_c * 512u;
                w25q_read_bytes(W25Q_NES_BASE + (uint32_t)nes_map[nidx] * W25Q_NES_STRIDE + off, out, 512u);
            }
        }
    }
}

static void send_ep2_chunk(void) {
    uint16_t n = tx_rem > 64u ? 64u : (uint16_t)tx_rem;
    memcpy(ep2_buf, tx_ptr, n);
    tx_ptr += n; tx_rem -= n;
    U_UEP2_TX_LEN = n;
    U_UEP2_TX_CTRL = (U_UEP2_TX_CTRL & ~0x03u) | 0x00u;
}

static void send_csw(void) {
    bot_state = BOT_CSW;
    ep2_buf[0] = 'U'; ep2_buf[1] = 'S'; ep2_buf[2] = 'B'; ep2_buf[3] = 'S';
    ep2_buf[4] = (uint8_t)cbw_tag; ep2_buf[5] = (uint8_t)(cbw_tag >> 8);
    ep2_buf[6] = (uint8_t)(cbw_tag >> 16); ep2_buf[7] = (uint8_t)(cbw_tag >> 24);
    ep2_buf[8] = 0; ep2_buf[9] = 0; ep2_buf[10] = 0; ep2_buf[11] = 0;
    ep2_buf[12] = csw_status;
    U_UEP2_TX_LEN = 13;
    U_UEP2_TX_CTRL = (U_UEP2_TX_CTRL & ~0x03u) | 0x00u;
}

static void handle_cbw(const uint8_t *cbw) {
    if (cbw[0] != 'U' || cbw[1] != 'S' || cbw[2] != 'B' || cbw[3] != 'C') return;
    cbw_tag = (uint32_t)cbw[4] | ((uint32_t)cbw[5] << 8) | ((uint32_t)cbw[6] << 16) | ((uint32_t)cbw[7] << 24);
    cbw_data_len = (uint32_t)cbw[8] | ((uint32_t)cbw[9] << 8) | ((uint32_t)cbw[10] << 16) | ((uint32_t)cbw[11] << 24);
    uint8_t op = cbw[15];
    csw_status = 0;

    switch (op) {
        case 0x00: case 0x1E: case 0x2F: case 0x35: case 0x1B:
            send_csw();
            break;
        case 0x12: {
            memset(tx_scratch, 0, 36);
            tx_scratch[1] = 0x80; tx_scratch[2] = 0x02; tx_scratch[3] = 0x02; tx_scratch[4] = 31;
            memcpy(tx_scratch + 8,  "OpenDMT ", 8);
            memcpy(tx_scratch + 16, "DMT-99 SHOTS    ", 16);
            memcpy(tx_scratch + 32, "1.0 ", 4);
            tx_ptr = tx_scratch; tx_rem = cbw_data_len < 36 ? cbw_data_len : 36;
            bot_state = BOT_DATA_IN;
            send_ep2_chunk();
            break;
        }
        case 0x03: {
            memset(tx_scratch, 0, 18);
            tx_scratch[0] = 0x70; tx_scratch[2] = sense_key; tx_scratch[7] = 10; tx_scratch[12] = sense_asc;
            sense_key = 0; sense_asc = 0;
            tx_ptr = tx_scratch; tx_rem = cbw_data_len < 18 ? cbw_data_len : 18;
            bot_state = BOT_DATA_IN;
            send_ep2_chunk();
            break;
        }
        case 0x25: {
            uint32_t last = DISK_SECTORS - 1u;
            tx_scratch[0] = (uint8_t)(last >> 24); tx_scratch[1] = (uint8_t)(last >> 16);
            tx_scratch[2] = (uint8_t)(last >> 8);  tx_scratch[3] = (uint8_t)last;
            tx_scratch[4] = 0; tx_scratch[5] = 0; tx_scratch[6] = 2; tx_scratch[7] = 0;
            tx_ptr = tx_scratch; tx_rem = 8;
            bot_state = BOT_DATA_IN;
            send_ep2_chunk();
            break;
        }
        case 0x1A: {
            memset(tx_scratch, 0, 4);
            tx_scratch[0] = 3; tx_scratch[2] = 0x00; // Silme desteği açık
            tx_ptr = tx_scratch; tx_rem = cbw_data_len < 4 ? cbw_data_len : 4;
            bot_state = BOT_DATA_IN;
            send_ep2_chunk();
            break;
        }
        case 0x28: // READ_10
            cur_lba = ((uint32_t)cbw[17] << 24) | ((uint32_t)cbw[18] << 16) | ((uint32_t)cbw[19] << 8) | cbw[20];
            cur_cnt = ((uint32_t)cbw[22] << 8) | cbw[23];
            if (cur_cnt == 0) { send_csw(); break; }
            build_sector(cur_lba++, tx_scratch);
            cur_cnt--;
            tx_ptr = tx_scratch; tx_rem = 512;
            bot_state = BOT_DATA_IN;
            send_ep2_chunk();
            break;
        case 0x2A: // WRITE_10 (Root dir'de 0xE5 silinen dosyaları W25Q64'ten siler)
            cur_lba = ((uint32_t)cbw[17] << 24) | ((uint32_t)cbw[18] << 16) | ((uint32_t)cbw[19] << 8) | cbw[20];
            cur_cnt = ((uint32_t)cbw[22] << 8) | cbw[23];
            wr_pos = 0;
            if (cur_cnt == 0) { send_csw(); break; }
            bot_state = BOT_DATA_OUT;
            break;
        default:
            sense_key = 0x07; sense_asc = 0x27; // Write Protected / Unsupported
            csw_status = 1;
            if (cbw_data_len && (cbw[12] & 0x80u)) {
                tx_rem = 0; cur_cnt = 0;
                bot_state = BOT_DATA_IN;
                U_UEP2_TX_LEN = 0;
                U_UEP2_TX_CTRL = (U_UEP2_TX_CTRL & ~0x03u) | 0x00u;
            } else {
                send_csw();
            }
            break;
    }
}

void usb_disk_start(void) {
    if (running) return;
    ss_count = w25q_ss_list(ss_slots);
    w25q_nes_load_table(nes_tbl);
    nes_cnt = 0;
    for (uint8_t i = 0; i < W25Q_NES_SLOTS; i++) {
        if (nes_tbl[i].used) nes_map[nes_cnt++] = i;
    }
    nes_wr_slot = -1;
    nes_wr_base_lba = 0;
    bot_state = BOT_CBW;
    dev_cfg = 0; pending_addr = 0; setup_req = 0;

    // USBFS clock: 144 MHz / 3 = 48 MHz, enable AHB USBFS
    wr(0x40021004u, (rd(0x40021004u) & ~(3u << 22)) | (2u << 22));
    wr(0x40021014u, rd(0x40021014u) | (1u << 12));

    U_BASE_CTRL = 0x04 | 0x02;
    for (volatile int i = 0; i < 1000; i++) {}
    U_BASE_CTRL = 0x00;
    U_INT_FG = 0xFF;
    U_INT_EN = 0x07;
    U_BASE_CTRL = 0x20 | 0x08 | 0x01;
    U_UEP2_3_MOD = 0x84;
    U_UEP0_DMA = (uint32_t)ep0_buf;
    U_UEP2_DMA = (uint32_t)ep2_buf;
    U_UEP3_DMA = (uint32_t)ep3_buf;
    U_UEP0_TX_LEN = 0;
    U_UEP0_RX_CTRL = 0x00;
    U_UEP3_RX_CTRL = 0x08 | 0x00;
    U_UEP0_TX_CTRL = 0x02;
    U_UEP2_TX_CTRL = 0x08 | 0x02;
    U_DEV_ADDR = 0;
    U_UDEV_CTRL = 0x80 | 0x01;
    running = true;
}

void usb_disk_stop(void) {
    if (!running) return;
    U_BASE_CTRL = 0x06;
    U_UDEV_CTRL = 0x00;
    running = false;
}

void usb_disk_poll(void) {
    if (!running) return;
    uint8_t fg = U_INT_FG;
    if (!fg) return;

    if (fg & 0x01u) {
        U_DEV_ADDR = 0;
        U_UEP0_RX_CTRL = 0x00; U_UEP0_TX_CTRL = 0x02;
        U_UEP2_TX_CTRL = 0x08 | 0x02; U_UEP3_RX_CTRL = 0x08 | 0x00;
        bot_state = BOT_CBW;
        U_INT_FG = 0x01u;
        return;
    }
    if (fg & 0x04u) U_INT_FG = 0x04u;
    if (!(fg & 0x02u)) { U_INT_FG = fg; return; }

    uint8_t st_reg = U_INT_ST;
    uint8_t tok = st_reg & 0x30u;
    uint8_t ep  = st_reg & 0x0Fu;
    // EP3 OUT için INT_BUSY koruması: önce EP3'ü NAK yap ve DMA buffer'ı kopyala, SONRA TRANSFER flag'ini temizle!
    if (tok == 0x00u && ep == 3u) {
        U_UEP3_RX_CTRL = (U_UEP3_RX_CTRL & ~0x03u) | 0x02u;
        uint16_t rlen = U_RX_LEN;
        uint8_t rx_copy[64];
        if (rlen > 64u) rlen = 64u;
        memcpy(rx_copy, ep3_buf, rlen);
        U_INT_FG = 0x02u;
        if (st_reg & 0x40u) {
            if (bot_state == BOT_CBW && rlen == 31u) {
                handle_cbw(rx_copy);
            } else if (bot_state == BOT_DATA_OUT) {
                uint16_t n = rlen;
                if (wr_pos + n > 512u) n = (uint16_t)(512u - wr_pos);
                memcpy(tx_scratch + wr_pos, rx_copy, n);
                wr_pos += n;
                if (wr_pos >= 512u) {
                    if (cur_lba >= ROOT_START_LBA && cur_lba < DATA_START_LBA) {
                        uint32_t base_e = (cur_lba - ROOT_START_LBA) * 16u;
                        for (uint32_t i = 0; i < 16u; i++) {
                            uint32_t e = base_e + i;
                            const uint8_t *d = tx_scratch + i * 32u;
                            if (e >= 1u && e <= ss_count && ss_slots[e - 1u] != 0xFFu && d[0] == 0xE5u) {
                                w25q_delete_slot(ss_slots[e - 1u]);
                                ss_slots[e - 1u] = 0xFFu;
                            } else if (e > ss_count && e <= (uint32_t)ss_count + nes_cnt &&
                                       nes_map[e - 1u - ss_count] != 0xFFu && d[0] == 0xE5u) {
                                uint32_t nidx = e - 1u - ss_count;
                                w25q_nes_delete_slot(nes_map[nidx]);
                                nes_map[nidx] = 0xFFu;
                            } else if (e >= 1u && nes_wr_slot >= 0 &&
                                       d[0] != 0 && d[0] != 0xE5u && d[11] != 0x0Fu &&
                                       d[8] == 'N' && d[9] == 'E' && d[10] == 'S') {
                                // Mevcut aktif bir NES dosyasının eski dizin kaydı mı?
                                bool is_old_active = false;
                                if (e > ss_count && e <= (uint32_t)ss_count + nes_cnt) {
                                    uint8_t ms = nes_map[e - 1u - ss_count];
                                    if (ms != 0xFFu && memcmp(nes_tbl[ms].name, d, 11) == 0) is_old_active = true;
                                }
                                uint32_t fsz = (uint32_t)d[28] | ((uint32_t)d[29] << 8) |
                                               ((uint32_t)d[30] << 16) | ((uint32_t)d[31] << 24);
                                if (!is_old_active && fsz >= 16400u && fsz <= W25Q_NES_MAX_BYTES) {
                                    w25q_nes_commit_slot((uint8_t)nes_wr_slot, (const char *)d, fsz);
                                    nes_tbl[nes_wr_slot].used = 1;
                                    nes_tbl[nes_wr_slot].size = fsz;
                                    memcpy(nes_tbl[nes_wr_slot].name, d, 11);
                                    if (nes_cnt < W25Q_NES_SLOTS) nes_map[nes_cnt++] = (uint8_t)nes_wr_slot;
                                    nes_wr_slot = -1;
                                }
                            }
                        }
                    } else if (cur_lba >= DATA_START_LBA) {
                        if (tx_scratch[0] == 'N' && tx_scratch[1] == 'E' && tx_scratch[2] == 'S' && tx_scratch[3] == 0x1Au) {
                            char tmp_name[11] = {'N','E','W','_','R','O','M',' ','N','E','S'};
                            int sl = w25q_nes_alloc_slot(tmp_name);
                            if (sl >= 0) {
                                nes_wr_slot = (int8_t)sl;
                                nes_wr_base_lba = cur_lba;
                            }
                        }
                        if (nes_wr_slot >= 0 && cur_lba >= nes_wr_base_lba) {
                            uint32_t off = (cur_lba - nes_wr_base_lba) * 512u;
                            if (off < W25Q_NES_MAX_BYTES) {
                                if ((off & 4095u) == 0u) w25q_nes_erase_4k((uint8_t)nes_wr_slot, off);
                                w25q_nes_write_page((uint8_t)nes_wr_slot, off, tx_scratch, 512u);
                            }
                        }
                    }
                    cur_lba++;
                    wr_pos = 0;
                    if (--cur_cnt == 0) send_csw();
                }
            }
        }
        U_UEP3_RX_CTRL = (U_UEP3_RX_CTRL & ~0x03u) | 0x00u;
        return;
    }
    if (tok == 0x20u && ep == 2u) {
        // EP2 IN için INT_BUSY koruması: önce NAK yap, sonra INT_FG temizle ki DMA eski ep2_buf[0..7]'yi okumasın!
        U_UEP2_TX_CTRL = (U_UEP2_TX_CTRL & ~0x03u) | 0x02u;
    }
    U_INT_FG = 0x02u;

    if (tok == 0x30u) { // SETUP (always EP0; CH32V303 INT_ST low nibble can be 0xE)
        setup_type = ep0_buf[0]; setup_req = ep0_buf[1];
        uint16_t wval = (uint16_t)ep0_buf[2] | ((uint16_t)ep0_buf[3] << 8);
        uint16_t wlen = (uint16_t)ep0_buf[6] | ((uint16_t)ep0_buf[7] << 8);
        ep0_ptr = NULL; ep0_rem = 0;
        bool stall = false;

        if ((setup_type & 0x60u) == 0x00u) {
            switch (setup_req) {
                case 0x06: {
                    uint8_t dt = (uint8_t)(wval >> 8), di = (uint8_t)(wval & 0xFFu);
                    if (dt == 1)      { ep0_ptr = dev_desc; ep0_rem = sizeof dev_desc; }
                    else if (dt == 2) { ep0_ptr = cfg_desc; ep0_rem = sizeof cfg_desc; }
                    else if (dt == 3) {
                        if (di == 0)      { ep0_ptr = str_lang; ep0_rem = sizeof str_lang; }
                        else if (di == 1) { ep0_ptr = str_mfg;  ep0_rem = sizeof str_mfg; }
                        else if (di == 2) { ep0_ptr = str_prod; ep0_rem = sizeof str_prod; }
                        else if (di == 3) { ep0_ptr = str_ser;  ep0_rem = sizeof str_ser; }
                        else stall = true;
                    } else stall = true;
                    break;
                }
                case 0x05: pending_addr = (uint8_t)(wval & 0x7Fu); break;
                case 0x09:
                    dev_cfg = (uint8_t)wval;
                    U_UEP2_TX_CTRL = 0x08 | 0x02; U_UEP3_RX_CTRL = 0x08 | 0x00;
                    bot_state = BOT_CBW;
                    break;
                case 0x08: ep0_buf[0] = dev_cfg; ep0_ptr = ep0_buf; ep0_rem = 1; break;
                case 0x00: ep0_buf[0] = 0; ep0_buf[1] = 0; ep0_ptr = ep0_buf; ep0_rem = 2; break;
                case 0x01:
                    U_UEP2_TX_CTRL = 0x08 | 0x02; U_UEP3_RX_CTRL = 0x08 | 0x00;
                    break;
                default: stall = true; break;
            }
        } else if ((setup_type & 0x60u) == 0x20u) {
            if (setup_req == 0xFE)      { ep0_buf[0] = 0; ep0_ptr = ep0_buf; ep0_rem = 1; }
            else if (setup_req == 0xFF) { bot_state = BOT_CBW; }
            else stall = true;
        } else stall = true;

        if (ep0_rem > wlen) ep0_rem = wlen;
        if (stall) {
            U_UEP0_TX_CTRL = 0x04 | 0x03; U_UEP0_RX_CTRL = 0x04 | 0x03;
        } else if (setup_type & 0x80u) {
            uint16_t n = ep0_rem > 64u ? 64u : ep0_rem;
            if (n && ep0_ptr != ep0_buf) memcpy(ep0_buf, ep0_ptr, n);
            ep0_ptr += n; ep0_rem -= n;
            U_UEP0_TX_LEN = n;
            U_UEP0_TX_CTRL = 0x04; U_UEP0_RX_CTRL = 0x04;
        } else {
            U_UEP0_TX_LEN = 0;
            U_UEP0_TX_CTRL = 0x04; U_UEP0_RX_CTRL = 0x04;
        }
    } else if (tok == 0x20u) {
        if (ep == 0) {
            if (setup_req == 0x05) { U_DEV_ADDR = (U_DEV_ADDR & 0x80u) | pending_addr; setup_req = 0; }
            if (ep0_rem) {
                uint16_t n = ep0_rem > 64u ? 64u : ep0_rem;
                memcpy(ep0_buf, ep0_ptr, n);
                ep0_ptr += n; ep0_rem -= n;
                U_UEP0_TX_LEN = n; U_UEP0_TX_CTRL ^= 0x04u;
            } else {
                U_UEP0_TX_LEN = 0; U_UEP0_TX_CTRL = 0x02u; U_UEP0_RX_CTRL = 0x04u;
            }
        } else if (ep == 2) {
            U_UEP2_TX_CTRL = (U_UEP2_TX_CTRL & ~0x03u) | 0x02u;
            if (bot_state == BOT_DATA_IN) {
                if (tx_rem) send_ep2_chunk();
                else if (cur_cnt) {
                    build_sector(cur_lba++, tx_scratch);
                    cur_cnt--;
                    tx_ptr = tx_scratch; tx_rem = 512;
                    send_ep2_chunk();
                } else send_csw();
            } else if (bot_state == BOT_CSW) {
                bot_state = BOT_CBW;
            }
        }
    } else if (tok == 0x00u) {
        if (ep == 0) {
            U_UEP0_RX_CTRL = 0x00u; U_UEP0_TX_CTRL = 0x02u;
        }
    }
}
