// SPDX-License-Identifier: GPL-3.0-or-later
#include "gallery.h"
#include "hw.h"
#include "sys.h"
#include "w25q.h"
#include "../game/nes.h"
#include "../ui/fonts.h"
#include "../ui/gfx.h"
#include "../ui/theme.h"
#include <string.h>

enum { GK_AUTO = 1, GK_V = 2, GK_NCV = 4, GK_HOLD = 8, GK_A = 16, GK_POWER = 32 };

// CH32V303 dahili Flash XIP NES ROM yuvası (44 KB: 0x08034000..0x0803EFFF, store.c 0x0803F000'dan önce)
#define NES_XIP_BASE 0x08034000u
#define FL_BASE      0x40022000u
#define FL_KEYR      (*(volatile uint32_t *)(FL_BASE + 0x04u))
#define FL_STATR     (*(volatile uint32_t *)(FL_BASE + 0x0Cu))
#define FL_CTLR      (*(volatile uint32_t *)(FL_BASE + 0x10u))
#define FL_ADDR      (*(volatile uint32_t *)(FL_BASE + 0x14u))

static nes_t g_nes;

enum { ITEM_NES = 0, ITEM_DEMO = 1, ITEM_BMP = 2 };
typedef struct {
    uint8_t kind;
    uint8_t slot;
    uint32_t size;
    char label[16];
} gal_item_t;

static void fmt_slot_name(char out[16], uint8_t slot) {
    uint32_t num = (uint32_t)slot + 1u;
    memcpy(out, "SHOT_000.BMP", 13);
    out[5] = (char)('0' + (num / 100u) % 10u);
    out[6] = (char)('0' + (num / 10u) % 10u);
    out[7] = (char)('0' + num % 10u);
}

static void fmt_fat11(char out[16], const char n11[11]) {
    int p = 0;
    for (int i = 0; i < 8 && n11[i] != ' ' && n11[i] != 0; i++) out[p++] = n11[i];
    out[p++] = '.';
    for (int i = 8; i < 11 && n11[i] != ' ' && n11[i] != 0; i++) out[p++] = n11[i];
    out[p] = 0;
}

static char *put_u8(char *p, uint8_t v) {
    if (v >= 10) *p++ = (char)('0' + (v / 10) % 10);
    *p++ = (char)('0' + v % 10);
    *p = 0;
    return p;
}

static uint8_t build_items(gal_item_t items[W25Q_NES_SLOTS + 1 + W25Q_SS_SLOTS]) {
    uint8_t n = 0;
    w25q_nes_entry_t ntbl[W25Q_NES_SLOTS];
    w25q_nes_load_table(ntbl);
    for (uint8_t i = 0; i < W25Q_NES_SLOTS; i++) {
        if (ntbl[i].used && ntbl[i].size >= 16400u) {
            items[n].kind = ITEM_NES;
            items[n].slot = i;
            items[n].size = ntbl[i].size;
            fmt_fat11(items[n].label, ntbl[i].name);
            n++;
        }
    }
    // Yerleşik açık kaynak test/demo ROM'u (0 telifli içerik)
    items[n].kind = ITEM_DEMO;
    items[n].slot = 0;
    items[n].size = (uint32_t)nes_builtin_rom_len;
    memcpy(items[n].label, "NES_DEMO.NES", 13);
    n++;

    uint8_t ss[W25Q_SS_SLOTS];
    uint8_t sc = w25q_ss_list(ss);
    for (uint8_t i = 0; i < sc; i++) {
        items[n].kind = ITEM_BMP;
        items[n].slot = ss[i];
        items[n].size = W25Q_SS_BMP_BYTES;
        fmt_slot_name(items[n].label, ss[i]);
        n++;
    }
    return n;
}

static bool stage_nes_to_xip(uint8_t slot, uint32_t size) {
    if (size > W25Q_NES_MAX_BYTES) size = W25Q_NES_MAX_BYTES;
    uint32_t src_base = W25Q_NES_BASE + (uint32_t)slot * W25Q_NES_STRIDE;
    uint8_t buf[256];

    // Zaten aynı ROM XIP yuvasında yüklüyse (ilk + son 256 B eşleşiyorsa) Flash yazmadan hemen başla
    w25q_read_bytes(src_base, buf, 256u);
    if (buf[0] != 'N' || buf[1] != 'E' || buf[2] != 'S' || buf[3] != 0x1Au) return false;
    bool same = (memcmp((const void *)NES_XIP_BASE, buf, 256u) == 0);
    if (same && size > 256u) {
        uint32_t tail = (size - 256u) & ~255u;
        w25q_read_bytes(src_base + tail, buf, 256u);
        same = (memcmp((const void *)(NES_XIP_BASE + tail), buf, 256u) == 0);
    }
    if (same) return true;

    if (FL_CTLR & 0x80u) { FL_KEYR = 0x45670123u; FL_KEYR = 0xCDEF89ABu; }
    for (uint32_t off = 0; off < size; off += 256u) {
        sys_feed();
        uint32_t addr = NES_XIP_BASE + off;
        if ((addr & 0xFFFu) == 0u) {
            FL_STATR = 0x34u;
            FL_CTLR = 2u;
            FL_ADDR = addr;
            FL_CTLR = 2u | 0x40u;
            for (uint32_t w = 0; w < 800000u && (FL_STATR & 1u); w++) {}
            FL_CTLR = 0u;
            FL_STATR = 0x20u;
        }
        w25q_read_bytes(src_base + off, buf, 256u);
        FL_STATR = 0x34u;
        FL_CTLR = 1u;
        for (uint32_t i = 0; i < 256u; i += 2u) {
            uint16_t hw = (uint16_t)buf[i] | ((uint16_t)buf[i + 1u] << 8);
            *(volatile uint16_t *)(addr + i) = hw;
            for (uint32_t w = 0; w < 400000u && (FL_STATR & 1u); w++) {}
        }
        FL_CTLR = 0u;
        FL_STATR = 0x20u;
    }
    return true;
}

static void run_nes_emulator(uint16_t *band_px, const uint8_t *rom, uint32_t len, bool builtin) {
    if (builtin) {
        nes_load_builtin(&g_nes);
    } else if (!nes_load_ines(&g_nes, rom, len)) {
        return;
    }
    while (keys_raw()) sys_feed();
    uint32_t next_frame = now_ms();
    for (;;) {
        uint32_t now = now_ms();
        if ((int32_t)(now - next_frame) < 0) { sys_feed(); continue; }
        next_frame = now + 16u;

        uint8_t raw = keys_raw();
        if (raw & GK_POWER) break;

        uint8_t pad = 0;
        if (raw & GK_AUTO) {
            if (raw & GK_HOLD) pad |= NES_BTN_START;
            else if (raw & GK_NCV) pad |= NES_BTN_B;
            else if (raw & GK_A) pad |= NES_BTN_SELECT;
            else pad |= NES_BTN_A;
        } else {
            if (raw & GK_HOLD) pad |= NES_BTN_UP;
            if (raw & GK_NCV)  pad |= NES_BTN_DOWN;
            if (raw & GK_A)    pad |= NES_BTN_LEFT;
            if (raw & GK_V)    pad |= NES_BTN_RIGHT;
        }

        nes_frame(&g_nes, pad);
        for (int y = 0; y < LCD_H; y += BAND_H) {
            band_t b = {band_px, y, BAND_H};
            nes_draw(&g_nes, &b);
            lcd_band(&b);
            sys_feed();
        }
    }
    while (keys_raw()) sys_feed();
}

static void draw_list(const ui_t *u, uint16_t *band_px, const gal_item_t *items, uint8_t count, uint8_t sel) {
    const theme_t *T = &themes[u->set.theme < THEME_N ? u->set.theme : 0];
    const fontset_t *F = &fontsets[u->set.font < FONT_N ? u->set.font : 0];
    char hdr[32];
    memcpy(hdr, "DOSYALAR (", 10);
    char *p = put_u8(hdr + 10, count);
    *p++ = ')';
    *p = 0;

    enum { VIS = 7, ROW_H = 24 };
    int first = 0;
    if (sel >= VIS) first = sel - VIS + 1;
    if (count > VIS && first > count - VIS) first = count - VIS;
    if (first < 0) first = 0;

    for (int y = 0; y < LCD_H; y += BAND_H) {
        sys_feed();
        band_t b = {band_px, y, BAND_H};
        gfx_rect(&b, 0, 0, LCD_W, LCD_H, T->bg);
        gfx_rect(&b, 0, 0, LCD_W, 30, T->pan);
        gfx_rect(&b, 0, 30, LCD_W, 1, T->line);
        gfx_text(&b, &F->m, 12, 21, hdr, T->acc, T->pan);

        for (int r = 0; r < VIS && first + r < count; r++) {
            int i = first + r;
            int top = 36 + r * ROW_H;
            bool is_sel = (i == sel);
            uint16_t bg = is_sel ? T->pan : T->bg;
            if (is_sel) {
                gfx_rect(&b, 0, top, 314, ROW_H, T->pan);
                gfx_rect(&b, 0, top, 3, ROW_H, T->acc);
            }
            const char *tag = items[i].kind == ITEM_BMP ? "150 KB" :
                              items[i].kind == ITEM_DEMO ? "DEMO" : "NES";
            gfx_text(&b, &F->m, 14, top + 17, items[i].label, is_sel ? T->fg : T->dim, bg);
            gfx_text(&b, &F->s, 252, top + 16, tag, is_sel ? T->acc : T->dim, bg);
        }
        if (count > VIS) {
            int track_h = VIS * ROW_H;
            int thumb_h = (track_h * VIS) / count;
            int thumb_y = 36 + ((track_h - thumb_h) * first) / (count - VIS);
            gfx_rect(&b, 316, 36, 2, track_h, T->pan);
            gfx_rect(&b, 316, thumb_y, 2, thumb_h, T->acc);
        }
        gfx_rect(&b, 0, 214, LCD_W, 26, T->pan);
        gfx_rect(&b, 0, 214, LCD_W, 1, T->line);
        gfx_text(&b, &F->s, 8, 231, "V:Ac/Oyna  mA:Sil  HOLD(1s):TumSS  AUTO:Cik", T->dim, T->pan);
        lcd_rect(0, y, LCD_W, BAND_H, band_px, LCD_W);
    }
}

static void draw_preview(const ui_t *u, uint16_t *band_px, uint8_t slot, uint8_t idx, uint8_t count) {
    const theme_t *T = &themes[u->set.theme < THEME_N ? u->set.theme : 0];
    const fontset_t *F = &fontsets[u->set.font < FONT_N ? u->set.font : 0];
    uint32_t base = W25Q_SS_BASE + (uint32_t)slot * W25Q_SS_STRIDE + 70u;

    char title[36], name[16];
    fmt_slot_name(name, slot);
    memcpy(title, name, 12);
    title[12] = ' '; title[13] = '(';
    char *p = put_u8(title + 14, (uint8_t)(idx + 1u));
    *p++ = '/';
    p = put_u8(p, count);
    *p++ = ')';
    *p = 0;

    for (int y = 0; y < LCD_H; y += BAND_H) {
        sys_feed();
        uint32_t off = (uint32_t)y * LCD_W * 2u;
        w25q_read_bytes(base + off, (uint8_t *)band_px, (uint32_t)(LCD_W * BAND_H * 2));
        if (y == 0) {
            band_t b = {band_px, 0, BAND_H};
            gfx_rect(&b, 0, 0, LCD_W, 20, T->pan);
            gfx_rect(&b, 0, 20, LCD_W, 1, T->acc);
            gfx_text(&b, &F->s, 6, 14, title, T->fg, T->pan);
            gfx_text(&b, &F->s, 174, 14, "HOLD:Sil  AUTO:Geri", T->acc, T->pan);
        }
        lcd_rect(0, y, LCD_W, BAND_H, band_px, LCD_W);
    }
}

static void quick_beep(bool en, uint32_t ms) {
    if (!en) return;
    beep_set(true);
    for (uint32_t t0 = now_ms(); now_ms() - t0 < ms; ) sys_feed();
    beep_set(false);
}

void gallery_run(const ui_t *u, uint16_t *band_px) {
    gal_item_t items[W25Q_NES_SLOTS + 1 + W25Q_SS_SLOTS];
    uint8_t count = build_items(items);
    uint8_t sel = 0;
    bool preview = false;
    bool dirty = true;
    bool long_done = false;
    keys_t ks = {0};

    while (keys_raw()) sys_feed();

    for (;;) {
        uint32_t t = now_ms();
        sys_feed();
        uint8_t down = keys_step(&ks, keys_raw(), t);
        uint32_t held = keys_held(&ks, t);

        if (down) long_done = false;
        if (down & GK_POWER) return;

        if (!preview) {
            if (down & GK_AUTO) return;
            if (count > 0) {
                if (down & GK_HOLD) {
                    sel = (uint8_t)((sel + count - 1u) % count);
                    quick_beep(u->set.buzzer != 0, 15);
                    dirty = true;
                }
                if (down & GK_NCV) {
                    sel = (uint8_t)((sel + 1u) % count);
                    quick_beep(u->set.buzzer != 0, 15);
                    dirty = true;
                }
                if (down & GK_V) {
                    quick_beep(u->set.buzzer != 0, 15);
                    if (items[sel].kind == ITEM_DEMO) {
                        run_nes_emulator(band_px, 0, 0, true);
                        dirty = true;
                    } else if (items[sel].kind == ITEM_NES) {
                        if (stage_nes_to_xip(items[sel].slot, items[sel].size)) {
                            run_nes_emulator(band_px, (const uint8_t *)NES_XIP_BASE, items[sel].size, false);
                        }
                        dirty = true;
                    } else {
                        preview = true;
                        dirty = true;
                    }
                }
                if (down & GK_A) {
                    bool del = false;
                    if (items[sel].kind == ITEM_BMP) del = w25q_delete_slot(items[sel].slot);
                    else if (items[sel].kind == ITEM_NES) del = w25q_nes_delete_slot(items[sel].slot);
                    if (del) {
                        count = build_items(items);
                        if (sel >= count && count > 0) sel = (uint8_t)(count - 1u);
                        quick_beep(u->set.buzzer != 0, 45);
                        dirty = true;
                    }
                }
                if ((ks.down & GK_HOLD) && held >= 1000u && !long_done) {
                    long_done = true;
                    w25q_delete_all();
                    count = build_items(items);
                    if (sel >= count && count > 0) sel = (uint8_t)(count - 1u);
                    quick_beep(u->set.buzzer != 0, 80);
                    dirty = true;
                }
            }
        } else {
            if (down & GK_AUTO) {
                preview = false;
                quick_beep(u->set.buzzer != 0, 15);
                dirty = true;
            } else if (down & GK_A) {
                do { sel = (uint8_t)((sel + count - 1u) % count); } while (items[sel].kind != ITEM_BMP);
                quick_beep(u->set.buzzer != 0, 12);
                dirty = true;
            } else if (down & GK_V) {
                do { sel = (uint8_t)((sel + 1u) % count); } while (items[sel].kind != ITEM_BMP);
                quick_beep(u->set.buzzer != 0, 12);
                dirty = true;
            } else if (down & GK_HOLD) {
                if (w25q_delete_slot(items[sel].slot)) {
                    count = build_items(items);
                    quick_beep(u->set.buzzer != 0, 45);
                    bool any_bmp = false;
                    for (uint8_t i = 0; i < count; i++) if (items[i].kind == ITEM_BMP) { any_bmp = true; break; }
                    if (!any_bmp) { sel = 0; preview = false; }
                    else {
                        if (sel >= count) sel = (uint8_t)(count - 1u);
                        while (items[sel].kind != ITEM_BMP) sel = (uint8_t)((sel + 1u) % count);
                    }
                    dirty = true;
                }
            }
        }

        if (dirty) {
            dirty = false;
            if (preview && count > 0 && items[sel].kind == ITEM_BMP)
                draw_preview(u, band_px, items[sel].slot, sel, count);
            else
                draw_list(u, band_px, items, count, sel);
        }
    }
}
