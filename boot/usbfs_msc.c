// SPDX-License-Identifier: GPL-3.0-or-later
#include "usbfs_msc.h"
#include "../hw/io.h"
#include <string.h>

// USBFS (0x50000000) registers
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

// Flash controller (0x40022000)
#define FL_BASE         0x40022000u
#define FL_KEYR         (*(volatile uint32_t *)(FL_BASE + 0x04u))
#define FL_STATR        (*(volatile uint32_t *)(FL_BASE + 0x0Cu))
#define FL_CTLR         (*(volatile uint32_t *)(FL_BASE + 0x10u))
#define FL_ADDR         (*(volatile uint32_t *)(FL_BASE + 0x14u))
#define FL_MODEKEYR     (*(volatile uint32_t *)(FL_BASE + 0x24u))

#define APP_BASE        0x08006400u
#define APP_END         0x0803F000u
#define APP_MAX_SIZE    (APP_END - APP_BASE) // 227 KB
#define DISK_SECTORS    512u                 // 256 KB virtual FAT16 disk
#define SECTOR_SIZE     512u
#define DATA_START_LBA  19u                  // 1 boot + 2 FAT + 16 root dir

static __attribute__((aligned(4))) uint8_t ep0_buf[64];
static __attribute__((aligned(4))) uint8_t ep2_buf[64]; // Bulk IN
static __attribute__((aligned(4))) uint8_t ep3_buf[64]; // Bulk OUT

// Virtual FAT16 metadata in RAM
static uint8_t fat_buf[1024];      // LBA 1..2 (2 sectors)
static uint8_t root_buf[1024];     // LBA 3..4 (32 root entries)
static uint8_t sector_buf[512];    // Staging buffer for 512-byte WRITE_10

// USB EP0 state
static const uint8_t *ep0_ptr;
static uint16_t ep0_rem;
static uint8_t  setup_req, setup_type, pending_addr, dev_cfg;

// BOT / SCSI state
enum { BOT_CBW = 0, BOT_DATA_IN, BOT_DATA_OUT, BOT_CSW };
static uint8_t  bot_state;
static uint32_t cbw_tag, cbw_data_len;
static uint8_t  csw_status;
static uint8_t  tx_scratch[512];
static const uint8_t *tx_ptr;
static uint32_t tx_rem;
static uint32_t cur_lba, cur_cnt, sec_pos;
static uint8_t  sense_key, sense_asc;

// Firmware tracking
static boot_usb_state_t st;
static uint16_t bin_cluster;
static uint32_t bin_size;
static uint32_t last_write_ms;
static bool     relocate_needed;

// ---- USB Descriptors ----
static const uint8_t dev_desc[18] = {
    18, 1, 0x00, 0x02, 0, 0, 0, 64,
    0x86, 0x1A, // WCH VID 0x1A86 (or generic)
    0x99, 0xD0, // Open-DMT99 PID 0xD099
    0x00, 0x01,
    1, 2, 3, 1
};

static const uint8_t cfg_desc[32] = {
    9, 2, 32, 0, 1, 1, 0, 0x80, 100,
    9, 4, 0, 0, 2, 0x08, 0x06, 0x50, 0, // MSC, SCSI, BOT
    7, 5, 0x82, 2, 64, 0, 0,            // EP2 IN (Bulk 64B)
    7, 5, 0x03, 2, 64, 0, 0             // EP3 OUT (Bulk 64B)
};

static const uint8_t str_lang[4] = { 4, 3, 0x09, 0x04 };
static const uint8_t str_mfg[22] = {
    22, 3, 'O',0,'p',0,'e',0,'n',0,'-',0,'D',0,'M',0,'T',0,'9',0,'9',0
};
static const uint8_t str_prod[26] = {
    26, 3, 'D',0,'M',0,'T',0,'-',0,'9',0,'9',0,' ',0,'B',0,'O',0,'O',0,'T',0
};
static const uint8_t str_ser[18] = {
    18, 3, 'D',0,'M',0,'T',0,'9',0,'9',0,'0',0,'0',0,'1',0
};

static const uint8_t boot_sec_hdr[62] = {
    0xEB, 0x3C, 0x90,
    'O','P','E','N','D','M','T','9',
    0x00, 0x02, // 512 bytes/sector
    0x01,       // 1 sector/cluster
    0x01, 0x00, // 1 reserved sector
    0x01,       // 1 FAT
    0x00, 0x01, // 256 root entries (16 sectors)
    (uint8_t)DISK_SECTORS, (uint8_t)(DISK_SECTORS >> 8),
    0xF8,       // media
    0x02, 0x00, // 2 sectors/FAT
    0x20, 0x00, // sectors/track
    0x01, 0x00, // heads
    0,0,0,0, 0,0,0,0,
    0x80, 0, 0x29,
    0x99, 0x00, 0x99, 0x20,
    'B','O','O','T',' ',' ',' ',' ',' ',' ',' ',
    'F','A','T','1','6',' ',' ',' '
};

// ---- Internal Flash helpers (256-byte Fast Erase + Fast Program) ----
static void fl_wait_mask(uint32_t mask) {
    for (uint32_t i = 0; i < 400000u; i++) {
        if (!(FL_STATR & mask)) return;
    }
}
static void fl_unlock_fast(void) {
    if (FL_CTLR & 0x80u) {
        FL_KEYR = 0x45670123u;
        FL_KEYR = 0xCDEF89ABu;
    }
    if (FL_CTLR & 0x8000u) {
        FL_MODEKEYR = 0x45670123u;
        FL_MODEKEYR = 0xCDEF89ABu;
    }
}
static void fl_write_256(uint32_t addr, const uint8_t *buf) {
    fl_unlock_fast();
    FL_STATR = 0x34u;
    FL_CTLR = 1u << 17; // FTER (256-byte fast erase)
    FL_ADDR = addr;
    FL_CTLR = (1u << 17) | (1u << 6); // FTER | STRT
    fl_wait_mask(1u);
    FL_CTLR = 1u << 16; // FTPG (256-byte fast program)
    for (uint32_t i = 0; i < 256u; i += 4u) {
        uint32_t w = (uint32_t)buf[i] | ((uint32_t)buf[i+1] << 8) |
                     ((uint32_t)buf[i+2] << 16) | ((uint32_t)buf[i+3] << 24);
        *(volatile uint32_t *)(addr + i) = w;
        fl_wait_mask(2u); // WRBSY
    }
    FL_CTLR = (1u << 16) | (1u << 21); // PG_STRT
    fl_wait_mask(1u);
    FL_CTLR = 0u;
}
static void fl_write_512(uint32_t addr, const uint8_t *buf) {
    if (addr < APP_BASE || addr + 512u > APP_END) return;
    wr(0x40003000u, 0xAAAAu); // feed IWDG
    fl_write_256(addr, buf);
    fl_write_256(addr + 256u, buf + 256u);
}

static void relocate_bin_to_app_base(void) {
    if (!relocate_needed || bin_cluster <= 2 || bin_size == 0 || bin_size > APP_MAX_SIZE) return;
    uint32_t src = APP_BASE + ((uint32_t)(bin_cluster - 2u) * 512u);
    if (src + bin_size > APP_END) return;
    static uint8_t pg[256];
    for (uint32_t off = 0; off < bin_size; off += 256u) {
        wr(0x40003000u, 0xAAAAu);
        uint32_t n = bin_size - off;
        if (n > 256u) n = 256u;
        memcpy(pg, (const void *)(src + off), n);
        if (n < 256u) memset(pg + n, 0xFF, 256u - n);
        fl_write_256(APP_BASE + off, pg);
    }
    relocate_needed = false;
}

static void scan_root_dir(void) {
    for (int i = 0; i < 32; i++) {
        const uint8_t *e = &root_buf[i * 32];
        if (e[0] == 0x00) break;
        if (e[0] == 0xE5 || e[0] == '.') continue;
        if (e[11] & 0x18u) continue; // Volume ID or Subdir
        if (e[8] == 'B' && e[9] == 'I' && e[10] == 'N') {
            uint16_t clus = (uint16_t)e[26] | ((uint16_t)e[27] << 8);
            uint32_t sz = (uint32_t)e[28] | ((uint32_t)e[29] << 8) | ((uint32_t)e[30] << 16) | ((uint32_t)e[31] << 24);
            if (clus >= 2 && sz >= 1024u && sz <= APP_MAX_SIZE) {
                bin_cluster = clus;
                bin_size = sz;
                st.total_bytes = sz;
                relocate_needed = (clus > 2);
                return;
            }
        }
    }
}

static void build_sector(uint32_t lba, uint8_t *out) {
    memset(out, 0, 512);
    if (lba == 0) {
        memcpy(out, boot_sec_hdr, sizeof(boot_sec_hdr));
        out[510] = 0x55; out[511] = 0xAA;
    } else if (lba == 1 || lba == 2) {
        memcpy(out, fat_buf + (lba - 1u) * 512u, 512);
    } else if (lba == 3 || lba == 4) {
        memcpy(out, root_buf + (lba - 3u) * 512u, 512);
    } else if (lba >= DATA_START_LBA && lba < DISK_SECTORS) {
        uint32_t addr = APP_BASE + (lba - DATA_START_LBA) * 512u;
        if (addr + 512u <= APP_END) memcpy(out, (const void *)addr, 512);
    }
}

static void commit_sector(uint32_t lba, const uint8_t *in, uint32_t now_ms) {
    if (lba == 1 || lba == 2) {
        memcpy(fat_buf + (lba - 1u) * 512u, in, 512);
    } else if (lba == 3 || lba == 4) {
        memcpy(root_buf + (lba - 3u) * 512u, in, 512);
        scan_root_dir();
    } else if (lba >= DATA_START_LBA && lba < DISK_SECTORS) {
        uint32_t addr = APP_BASE + (lba - DATA_START_LBA) * 512u;
        if (addr + 512u <= APP_END) {
            fl_write_512(addr, in);
            st.writing = true;
            st.bytes_written += 512u;
            last_write_ms = now_ms;
        }
    }
}

// ---- BOT / SCSI ----
static void send_ep2_chunk(void) {
    uint16_t n = tx_rem > 64u ? 64u : (uint16_t)tx_rem;
    if (n) memcpy(ep2_buf, tx_ptr, n);
    tx_ptr += n;
    tx_rem -= n;
    U_UEP2_TX_LEN = n;
    U_UEP2_TX_CTRL = (U_UEP2_TX_CTRL & ~0x03u) | 0x00u; // T_RES_ACK
}

static void send_csw(void) {
    bot_state = BOT_CSW;
    ep2_buf[0] = 'U'; ep2_buf[1] = 'S'; ep2_buf[2] = 'B'; ep2_buf[3] = 'S';
    ep2_buf[4] = (uint8_t)cbw_tag;
    ep2_buf[5] = (uint8_t)(cbw_tag >> 8);
    ep2_buf[6] = (uint8_t)(cbw_tag >> 16);
    ep2_buf[7] = (uint8_t)(cbw_tag >> 24);
    ep2_buf[8] = 0; ep2_buf[9] = 0; ep2_buf[10] = 0; ep2_buf[11] = 0;
    ep2_buf[12] = csw_status;
    U_UEP2_TX_LEN = 13;
    U_UEP2_TX_CTRL = (U_UEP2_TX_CTRL & ~0x03u) | 0x00u;
}

static void handle_cbw(const uint8_t *cbw, uint32_t now_ms) {
    if (cbw[0] != 'U' || cbw[1] != 'S' || cbw[2] != 'B' || cbw[3] != 'C') return;
    cbw_tag = (uint32_t)cbw[4] | ((uint32_t)cbw[5] << 8) | ((uint32_t)cbw[6] << 16) | ((uint32_t)cbw[7] << 24);
    cbw_data_len = (uint32_t)cbw[8] | ((uint32_t)cbw[9] << 8) | ((uint32_t)cbw[10] << 16) | ((uint32_t)cbw[11] << 24);
    uint8_t op = cbw[15];
    csw_status = 0;

    switch (op) {
        case 0x00: // TEST_UNIT_READY
        case 0x1E: // PREVENT_ALLOW_MEDIUM_REMOVAL
        case 0x2F: // VERIFY_10
        case 0x35: // SYNCHRONIZE_CACHE
            if (op == 0x35 && bin_size >= 1024u && st.bytes_written >= bin_size) {
                relocate_bin_to_app_base();
                st.done = true;
            }
            send_csw();
            break;
        case 0x1B: // START_STOP_UNIT (eject)
            if ((cbw[19] & 0x03u) == 0x02u && bin_size >= 1024u && st.bytes_written >= bin_size) {
                relocate_bin_to_app_base();
                st.done = true;
            }
            send_csw();
            break;
        case 0x12: { // INQUIRY
            memset(tx_scratch, 0, 36);
            tx_scratch[0] = 0x00; tx_scratch[1] = 0x80; tx_scratch[2] = 0x02; tx_scratch[3] = 0x02;
            tx_scratch[4] = 31;
            memcpy(tx_scratch + 8,  "OpenDMT ", 8);
            memcpy(tx_scratch + 16, "DMT-99 BOOT     ", 16);
            memcpy(tx_scratch + 32, "1.0 ", 4);
            tx_ptr = tx_scratch;
            tx_rem = cbw_data_len < 36 ? cbw_data_len : 36;
            bot_state = BOT_DATA_IN;
            send_ep2_chunk();
            break;
        }
        case 0x03: { // REQUEST_SENSE
            memset(tx_scratch, 0, 18);
            tx_scratch[0] = 0x70; tx_scratch[2] = sense_key; tx_scratch[7] = 10; tx_scratch[12] = sense_asc;
            sense_key = 0; sense_asc = 0;
            tx_ptr = tx_scratch;
            tx_rem = cbw_data_len < 18 ? cbw_data_len : 18;
            bot_state = BOT_DATA_IN;
            send_ep2_chunk();
            break;
        }
        case 0x25: { // READ_CAPACITY_10
            uint32_t last = DISK_SECTORS - 1u;
            tx_scratch[0] = (uint8_t)(last >> 24); tx_scratch[1] = (uint8_t)(last >> 16);
            tx_scratch[2] = (uint8_t)(last >> 8);  tx_scratch[3] = (uint8_t)last;
            tx_scratch[4] = 0; tx_scratch[5] = 0; tx_scratch[6] = 2; tx_scratch[7] = 0; // 512
            tx_ptr = tx_scratch; tx_rem = 8;
            bot_state = BOT_DATA_IN;
            send_ep2_chunk();
            break;
        }
        case 0x1A: { // MODE_SENSE_6
            memset(tx_scratch, 0, 4);
            tx_scratch[0] = 3;
            tx_ptr = tx_scratch;
            tx_rem = cbw_data_len < 4 ? cbw_data_len : 4;
            bot_state = BOT_DATA_IN;
            send_ep2_chunk();
            break;
        }
        case 0x28: // READ_10
            cur_lba = ((uint32_t)cbw[17] << 24) | ((uint32_t)cbw[18] << 16) | ((uint32_t)cbw[19] << 8) | cbw[20];
            cur_cnt = ((uint32_t)cbw[22] << 8) | cbw[23];
            st.usb_mounted = true;
            if (cur_cnt == 0) { send_csw(); break; }
            build_sector(cur_lba++, tx_scratch);
            cur_cnt--;
            tx_ptr = tx_scratch; tx_rem = 512;
            bot_state = BOT_DATA_IN;
            send_ep2_chunk();
            break;
        case 0x2A: // WRITE_10
            cur_lba = ((uint32_t)cbw[17] << 24) | ((uint32_t)cbw[18] << 16) | ((uint32_t)cbw[19] << 8) | cbw[20];
            cur_cnt = ((uint32_t)cbw[22] << 8) | cbw[23];
            sec_pos = 0;
            last_write_ms = now_ms;
            if (cur_cnt == 0) { send_csw(); break; }
            bot_state = BOT_DATA_OUT;
            break;
        default:
            sense_key = 0x05; sense_asc = 0x20;
            csw_status = 1;
            if (cbw_data_len && (cbw[12] & 0x80u)) {
                tx_rem = 0;
                bot_state = BOT_DATA_IN;
                U_UEP2_TX_LEN = 0;
                U_UEP2_TX_CTRL = (U_UEP2_TX_CTRL & ~0x03u) | 0x00u;
            } else {
                send_csw();
            }
            break;
    }
}

void boot_usb_init(void) {
    memset(&st, 0, sizeof(st));
    memset(fat_buf, 0, sizeof(fat_buf));
    memset(root_buf, 0, sizeof(root_buf));
    fat_buf[0] = 0xF8; fat_buf[1] = 0xFF; fat_buf[2] = 0xFF; fat_buf[3] = 0xFF;
    memcpy(root_buf, "BOOT       ", 11);
    root_buf[11] = 0x08; // Volume Label

    // USBFS clock: 144 MHz / 3 = 48 MHz, enable AHB USBFS
    wr(0x40021004u, (rd(0x40021004u) & ~(3u << 22)) | (2u << 22));
    wr(0x40021014u, rd(0x40021014u) | (1u << 12));

    U_BASE_CTRL = 0x04 | 0x02; // RESET_SIE | CLR_ALL
    for (volatile int i = 0; i < 1000; i++) {}
    U_BASE_CTRL = 0x00;
    U_INT_FG = 0xFF;
    U_INT_EN = 0x07; // Enable BUS_RST | TRANSFER | SUSPEND flags
    U_BASE_CTRL = 0x20 | 0x08 | 0x01; // DEV_PU_EN | INT_BUSY | DMA_EN
    U_UEP2_3_MOD = 0x84; // USBFS_UEP3_RX_EN (0x80) | USBFS_UEP2_TX_EN (0x04)
    U_UEP0_DMA = (uint32_t)ep0_buf;
    U_UEP2_DMA = (uint32_t)ep2_buf;
    U_UEP3_DMA = (uint32_t)ep3_buf;
    U_UEP0_TX_LEN = 0;
    U_UEP0_RX_CTRL = 0x00; // R_RES_ACK
    U_UEP3_RX_CTRL = 0x08 | 0x00; // R_AUTO_TOG | R_RES_ACK
    U_UEP0_TX_CTRL = 0x02; // T_RES_NAK
    U_UEP2_TX_CTRL = 0x08 | 0x02; // T_AUTO_TOG | T_RES_NAK
    U_DEV_ADDR = 0;
    U_UDEV_CTRL = 0x80 | 0x01; // UD_PD_DIS | UD_PORT_EN
}

void boot_usb_poll(uint32_t now_ms) {
    // Auto-finish 1.5s after last write if a valid .BIN was written
    if (st.writing && !st.done && bin_size >= 1024u && st.bytes_written >= bin_size &&
        (now_ms - last_write_ms) >= 1500u) {
        relocate_bin_to_app_base();
        st.done = true;
    }

    uint8_t fg = U_INT_FG;
    if (!fg) return;

    if (fg & 0x01u) { // BUS_RST
        U_DEV_ADDR = 0;
        U_UEP0_RX_CTRL = 0x00;
        U_UEP0_TX_CTRL = 0x02;
        U_UEP2_TX_CTRL = 0x08 | 0x02;
        U_UEP3_RX_CTRL = 0x08 | 0x00;
        bot_state = BOT_CBW;
        U_INT_FG = 0x01u;
        return;
    }
    if (fg & 0x04u) { // SUSPEND
        U_INT_FG = 0x04u;
    }
    if (!(fg & 0x02u)) { // TRANSFER
        U_INT_FG = fg;
        return;
    }

    uint8_t st_reg = U_INT_ST;
    U_INT_FG = 0x02u; // Clear TRANSFER BEFORE re-arming any endpoint!
    uint8_t tok = st_reg & 0x30u;
    uint8_t ep = st_reg & 0x0Fu;

    if (tok == 0x30u) { // SETUP (always EP0; CH32V303 INT_ST low nibble can be 0xE on SETUP)
        uint16_t wlen = (uint16_t)ep0_buf[6] | ((uint16_t)ep0_buf[7] << 8);
        uint16_t wval = (uint16_t)ep0_buf[2] | ((uint16_t)ep0_buf[3] << 8);
        setup_type = ep0_buf[0];
        setup_req  = ep0_buf[1];
        ep0_rem = 0;
        uint16_t len = 0;
        bool stall = false;

        if ((setup_type & 0x60u) == 0x00u) { // Standard
            switch (setup_req) {
                case 0x06: { // GET_DESCRIPTOR
                    uint8_t dt = (uint8_t)(wval >> 8), di = (uint8_t)wval;
                    if (dt == 1) { ep0_ptr = dev_desc; len = sizeof(dev_desc); }
                    else if (dt == 2) { ep0_ptr = cfg_desc; len = sizeof(cfg_desc); }
                    else if (dt == 3) {
                        if (di == 0) { ep0_ptr = str_lang; len = sizeof(str_lang); }
                        else if (di == 1) { ep0_ptr = str_mfg; len = sizeof(str_mfg); }
                        else if (di == 2) { ep0_ptr = str_prod; len = sizeof(str_prod); }
                        else if (di == 3) { ep0_ptr = str_ser; len = sizeof(str_ser); }
                        else stall = true;
                    } else stall = true;
                    if (!stall) {
                        if (len > wlen) len = wlen;
                        ep0_rem = len;
                    }
                    break;
                }
                case 0x05: // SET_ADDRESS
                    pending_addr = (uint8_t)(wval & 0x7Fu);
                    break;
                case 0x09: // SET_CONFIGURATION
                    dev_cfg = (uint8_t)wval;
                    U_UEP2_TX_CTRL = 0x08 | 0x02; // AUTO_TOG, DATA0, NAK
                    U_UEP3_RX_CTRL = 0x08 | 0x00; // AUTO_TOG, DATA0, ACK
                    bot_state = BOT_CBW;
                    break;
                case 0x08: // GET_CONFIGURATION
                    ep0_buf[0] = dev_cfg; ep0_ptr = ep0_buf; ep0_rem = 1;
                    break;
                case 0x00: // GET_STATUS
                    ep0_buf[0] = 0; ep0_buf[1] = 0; ep0_ptr = ep0_buf; ep0_rem = 2;
                    break;
                case 0x01: // CLEAR_FEATURE
                    if ((ep0_buf[4] & 0x0Fu) == 2u) U_UEP2_TX_CTRL = 0x08 | 0x02;
                    if ((ep0_buf[4] & 0x0Fu) == 3u) U_UEP3_RX_CTRL = 0x08 | 0x00;
                    break;
                default:
                    stall = true;
                    break;
            }
        } else if ((setup_type & 0x60u) == 0x20u) { // Class (MSC)
            if (setup_req == 0xFE) { // GET_MAX_LUN
                ep0_buf[0] = 0; ep0_ptr = ep0_buf; ep0_rem = 1;
            } else if (setup_req == 0xFF) { // BULK_ONLY_RESET
                U_UEP2_TX_CTRL = 0x08 | 0x02;
                U_UEP3_RX_CTRL = 0x08 | 0x00;
                bot_state = BOT_CBW;
            } else stall = true;
        } else stall = true;

        if (stall) {
            U_UEP0_TX_CTRL = 0x04 | 0x03; // T_TOG | STALL
            U_UEP0_RX_CTRL = 0x04 | 0x03;
        } else if (setup_type & 0x80u) {
            uint16_t n = ep0_rem > 64u ? 64u : ep0_rem;
            if (n && ep0_ptr != ep0_buf) memcpy(ep0_buf, ep0_ptr, n);
            ep0_ptr += n; ep0_rem -= n;
            U_UEP0_TX_LEN = n;
            U_UEP0_TX_CTRL = 0x04 | 0x00; // DATA1, ACK
            U_UEP0_RX_CTRL = 0x04 | 0x00; // DATA1, ACK
        } else {
            U_UEP0_TX_LEN = 0;
            U_UEP0_TX_CTRL = 0x04 | 0x00; // DATA1, ACK
            U_UEP0_RX_CTRL = 0x04 | 0x00;
        }
    } else if (tok == 0x20u) { // IN
        if (ep == 0) {
            if (setup_req == 0x05) {
                U_DEV_ADDR = (U_DEV_ADDR & 0x80u) | pending_addr;
                setup_req = 0;
            }
            if (ep0_rem) {
                uint16_t n = ep0_rem > 64u ? 64u : ep0_rem;
                memcpy(ep0_buf, ep0_ptr, n);
                ep0_ptr += n; ep0_rem -= n;
                U_UEP0_TX_LEN = n;
                U_UEP0_TX_CTRL ^= 0x04u;
            } else {
                U_UEP0_TX_LEN = 0;
                U_UEP0_TX_CTRL = 0x02u; // NAK
                U_UEP0_RX_CTRL = 0x04u | 0x00u; // DATA1, ACK
            }
        } else if (ep == 2) {
            U_UEP2_TX_CTRL = (U_UEP2_TX_CTRL & ~0x03u) | 0x02u; // NAK first (AUTO_TOG handles DATA0/1)
            if (bot_state == BOT_DATA_IN) {
                if (tx_rem) {
                    send_ep2_chunk();
                } else if (cur_cnt) {
                    build_sector(cur_lba++, tx_scratch);
                    cur_cnt--;
                    tx_ptr = tx_scratch; tx_rem = 512;
                    send_ep2_chunk();
                } else {
                    send_csw();
                }
            } else if (bot_state == BOT_CSW) {
                bot_state = BOT_CBW;
            }
        }
    } else if (tok == 0x00u) { // OUT
        if (ep == 0) {
            U_UEP0_RX_CTRL = 0x00u;
            U_UEP0_TX_CTRL = 0x02u;
        } else if (ep == 3 && (st_reg & 0x40u)) { // TOG_OK
            uint16_t rlen = U_RX_LEN;
            U_UEP3_RX_CTRL = (U_UEP3_RX_CTRL & ~0x03u) | 0x02u; // NAK while processing (AUTO_TOG handles DATA0/1)
            if (bot_state == BOT_CBW && rlen == 31u) {
                handle_cbw(ep3_buf, now_ms);
            } else if (bot_state == BOT_DATA_OUT) {
                uint16_t off = 0;
                while (off < rlen && cur_cnt) {
                    uint16_t take = 512u - (uint16_t)sec_pos;
                    if (take > rlen - off) take = rlen - off;
                    memcpy(sector_buf + sec_pos, ep3_buf + off, take);
                    sec_pos += take;
                    off += take;
                    if (sec_pos == 512u) {
                        commit_sector(cur_lba++, sector_buf, now_ms);
                        sec_pos = 0;
                        cur_cnt--;
                    }
                }
                if (cur_cnt == 0) send_csw();
            }
            U_UEP3_RX_CTRL = (U_UEP3_RX_CTRL & ~0x03u) | 0x00u; // ACK again
        }
    }
}

boot_usb_state_t boot_usb_state(void) { return st; }
