// SPDX-License-Identifier: GPL-3.0-or-later
#include "gallery.h"
#include "hw.h"
#include "link.h"
#include "sys.h"
#include "w25q.h"
#include "../game/nes.h"
#include "../game/voltdoom.h"
#include "../ui/draw.h"
#include "../ui/fonts.h"
#include "../ui/gfx.h"
#include "../ui/lang.h"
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

static void quick_beep(bool en, uint32_t ms) {
    if (!en) return;
    beep_set(true);
    for (uint32_t t0 = now_ms(); now_ms() - t0 < ms; ) sys_feed();
    beep_set(false);
}

static void show_loading(const ui_t *u, uint16_t *band_px, const char *msg) {
    const theme_t *T = &themes[u->set.theme < THEME_N ? u->set.theme : 0];
    const fontset_t *F = &fontsets[u->set.font < FONT_N ? u->set.font : 0];
    for (int y = 0; y < LCD_H; y += BAND_H) {
        sys_feed();
        band_t b = {band_px, y, BAND_H};
        gfx_rect(&b, 0, 0, LCD_W, LCD_H, T->bg);
        gfx_text(&b, &F->m, 88, 124, msg, T->acc, T->bg);
        lcd_rect(0, y, LCD_W, BAND_H, band_px, LCD_W);
    }
}

static bool stage_nes_to_xip(const ui_t *u, uint16_t *band_px, uint8_t slot, uint32_t size) {
    if (size > W25Q_NES_MAX_BYTES) size = W25Q_NES_MAX_BYTES;
    uint32_t src_base = W25Q_NES_BASE + (uint32_t)slot * W25Q_NES_STRIDE;
    uint8_t buf[256];

    w25q_read_bytes(src_base, buf, 256u);
    if (buf[0] != 'N' || buf[1] != 'E' || buf[2] != 'S' || buf[3] != 0x1Au) return false;
    // Tüm ROM'u XIP Flash ile tam karşılaştır (1 bayt bile farklıysa yeniden yaz!)
    bool same = true;
    for (uint32_t off = 0; off < size; off += 256u) {
        sys_feed();
        uint32_t chk = (size - off) < 256u ? (size - off) : 256u;
        w25q_read_bytes(src_base + off, buf, chk);
        if (memcmp((const void *)(NES_XIP_BASE + off), buf, chk) != 0) { same = false; break; }
    }
    if (same) return true;

    show_loading(u, band_px, "ROM YUKLENIYOR...");
    __asm__ volatile("csrci mstatus, 8"); // Flash PER/PG sırasında USART1 kesmesini kapat!
    if (FL_CTLR & 0x80u) { FL_KEYR = 0x45670123u; FL_KEYR = 0xCDEF89ABu; }
    bool ok = true;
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
        uint32_t chk = (size - off) < 256u ? (size - off) : 256u;
        if (memcmp((const void *)addr, buf, chk) != 0) { ok = false; break; }
    }
    FL_CTLR = 0x8080u; // LOCK + FLOCK
    __asm__ volatile("csrsi mstatus, 8");
    return ok;
}

static void run_nes_emulator(uint16_t *band_px, const uint8_t *rom, uint32_t len, bool builtin, bool sound_on) {
    beep_set(false);
    if (builtin) {
        nes_load_builtin(&g_nes);
    } else if (!nes_load_ines(&g_nes, rom, len)) {
        return;
    }
    while (keys_raw()) sys_feed();
    // Sol/sağ 32px çerçeveyi 1 kez çiz, oyun döngüsünde sadece 256px oyun alanını yenile!
    for (int i = 0; i < LCD_W * BAND_H; i++) band_px[i] = 0x0841u;
    for (int y = 0; y < LCD_H; y += BAND_H) {
        lcd_rect(0, y, LCD_W, BAND_H, band_px, LCD_W);
        sys_feed();
    }
    link_reset_pad();
    uint32_t next_frame = now_ms();
    uint32_t fcnt = 0;
    for (;;) {
        uint32_t now = now_ms();
        if ((int32_t)(now - next_frame) < 0) { link_poll_pad(); sys_feed(); continue; }
        next_frame = now + 16u;

        uint8_t raw = keys_raw();
        if (raw & GK_POWER) break;

        uint8_t pad = link_poll_pad();
        if ((raw & GK_HOLD) && (raw & GK_NCV)) {
            pad |= NES_BTN_START; // HOLD + NCV = kolay START
        } else if (raw & GK_AUTO) {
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
        if (sound_on) beep_freq(g_nes.audio_hz);
        // 60 Hz gerçek oyun hızı + 20-30 FPS akıcı çizim (3 karede 1 LCD -> kasma biter!)
        if (++fcnt >= 3u) {
            fcnt = 0;
            for (int y = 0; y < LCD_H; y += BAND_H) {
                band_t b = {band_px, y, BAND_H};
                nes_draw(&g_nes, &b);
                lcd_rect(NES_X_OFF, y, NES_SCREEN_W, BAND_H, band_px + NES_X_OFF, LCD_W);
                sys_feed();
            }
        }
    }
    beep_freq(0);
    while (keys_raw()) sys_feed();
}

// ---- 1. AYARLAR -> DOSYALAR: 0. satır Oyunlar klasörü, sonraki satırlar ekran görüntüleri (slots[sel-1]) ----
static void draw_ss_list(const ui_t *u, uint16_t *band_px, const uint8_t *slots, uint8_t count, uint8_t sel) {
    const theme_t *T = &themes[u->set.theme < THEME_N ? u->set.theme : 0];
    const fontset_t *F = &fontsets[u->set.font < FONT_N ? u->set.font : 0];
    char hdr[32], name[16];
    memcpy(hdr, "DOSYALAR (", 10);
    char *p = put_u8(hdr + 10, count);
    *p++ = '/';
    p = put_u8(p, W25Q_SS_SLOTS);
    *p++ = ')';
    *p = 0;

    enum { VIS = 7, ROW_H = 24 };
    int rows = count + 1; // 0. satır klasör; count == 0 ise yalnızca o satır
    int first = 0;
    if (sel >= VIS) first = sel - VIS + 1;
    if (rows > VIS && first > rows - VIS) first = rows - VIS;
    if (first < 0) first = 0;

    for (int y = 0; y < LCD_H; y += BAND_H) {
        sys_feed();
        band_t b = {band_px, y, BAND_H};
        dc_t d = {u, &b, T, F, 0}; // dr_pill yalnızca d->b ve d->u'yu kullanır
        gfx_rect(&b, 0, 0, LCD_W, LCD_H, T->bg);
        gfx_rect(&b, 0, 0, LCD_W, 30, T->pan);
        gfx_rect(&b, 0, 30, LCD_W, 1, T->line);
        gfx_text(&b, &F->m, 12, 21, hdr, T->acc, T->pan);

        for (int r = 0; r < VIS && first + r < rows; r++) {
            int i = first + r;
            int top = 36 + r * ROW_H;
            bool is_sel = (i == sel);
            bool mat = dr_material(&d);
            uint16_t bg = is_sel ? (mat ? T->sf2 : T->pan) : T->bg;
            uint16_t fg = is_sel ? T->fg : T->dim;
            if (is_sel && mat) dr_pill(&d, 4, top + 1, 306, ROW_H - 2, T->sf2);
            else if (is_sel) {
                gfx_rect(&b, 0, top, 314, ROW_H, T->pan);
                gfx_rect(&b, 0, top, 3, ROW_H, T->acc);
            }
            if (i == 0) {
                // Klasör simgesi: sekme + gövde
                gfx_rect(&b, 12, top + 7, 8, 3, fg);
                gfx_rect(&b, 12, top + 10, 18, 11, fg);
                gfx_text(&b, &F->m, 40, top + 17, tr(u->set.lang, STR_GAMES), fg, bg);
            } else {
                // Ekran çerçevesi simgesi + SS etiketi + dosya adı
                gfx_rect(&b, 12, top + 6, 18, 13, fg);
                gfx_rect(&b, 14, top + 8, 14, 9, bg);
                gfx_text(&b, &F->s, 38, top + 16, tr(u->set.lang, STR_SS_TAG), is_sel ? T->acc : T->dim, bg);
                fmt_slot_name(name, slots[i - 1]);
                gfx_text(&b, &F->m, 62, top + 17, name, fg, bg);
                gfx_text(&b, &F->s, 250, top + 16, "150 KB", is_sel ? T->acc : T->dim, bg);
            }
        }
        if (rows > VIS) {
            int track_h = VIS * ROW_H;
            int thumb_h = (track_h * VIS) / rows;
            int thumb_y = 36 + ((track_h - thumb_h) * first) / (rows - VIS);
            gfx_rect(&b, 316, 36, 2, track_h, T->pan);
            gfx_rect(&b, 316, thumb_y, 2, thumb_h, T->acc);
        }
        gfx_rect(&b, 0, 214, LCD_W, 26, T->pan);
        gfx_rect(&b, 0, 214, LCD_W, 1, T->line);
        gfx_text(&b, &F->s, 8, 231,
                 sel == 0 ? "V:Ac  AUTO:Cik" : "V:Gor  mA:Sil  HOLD(1s):Tum  AUTO:Cik",
                 T->dim, T->pan);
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
            dc_t dc = {u, &b, T, F, 0};
            if (dr_material(&dc)) { // Material: resmin üstünde başlık kartı
                dr_card(&dc, 4, 2, 312, 22, T->sf1);
                gfx_text(&b, &F->s, 14, 15, title, T->fg, T->sf1);
                gfx_text(&b, &F->s, 182, 15, "HOLD:Sil  AUTO:Geri", T->acc, T->sf1);
            } else {
                gfx_rect(&b, 0, 0, LCD_W, 20, T->pan);
                gfx_rect(&b, 0, 20, LCD_W, 1, T->acc);
                gfx_text(&b, &F->s, 6, 14, title, T->fg, T->pan);
                gfx_text(&b, &F->s, 174, 14, "HOLD:Sil  AUTO:Geri", T->acc, T->pan);
            }
        }
        lcd_rect(0, y, LCD_W, BAND_H, band_px, LCD_W);
    }
}

// Silme onayı: varsayılan HAYIR. HOLD/NCV seçer, V seçileni onaylar, mA (ikinci basış) = EVET, AUTO/POWER = iptal.
static bool confirm_delete(const ui_t *u, uint16_t *band_px, const char *what) {
    const theme_t *T = &themes[u->set.theme < THEME_N ? u->set.theme : 0];
    const fontset_t *F = &fontsets[u->set.font < FONT_N ? u->set.font : 0];
    keys_t ks = {0};
    bool yes = false, dirty = true;
    while (keys_raw()) sys_feed();
    for (;;) {
        sys_feed();
        uint8_t d = keys_step(&ks, keys_raw(), now_ms());
        if (d & (GK_AUTO | GK_POWER)) return false;
        if (d & GK_A) return true;
        if (d & GK_V) return yes;
        if (d & (GK_HOLD | GK_NCV)) { yes = !yes; dirty = true; }
        if (!dirty) continue;
        dirty = false;
        for (int y = 0; y < LCD_H; y += BAND_H) {
            sys_feed();
            band_t b = {band_px, y, BAND_H};
            dc_t dc = {u, &b, T, F, 0};
            bool mat = dr_material(&dc);
            uint16_t pc = mat ? T->sf1 : T->pan;   // panel zemini
            uint16_t off = mat ? T->sf2 : T->line; // seçili olmayan düğme
            gfx_rect(&b, 0, 0, LCD_W, LCD_H, T->bg);
            if (mat) dr_card(&dc, 20, 60, 280, 120, pc);
            else {
                gfx_rect(&b, 20, 60, 280, 120, pc);
                gfx_rect(&b, 20, 60, 280, 2, T->warn);
            }
            gfx_text(&b, &F->m, 36, 92, "EMIN MISIN? SILINECEK:", T->fg, pc);
            gfx_text(&b, &F->m, 36, 116, what, T->warn, pc);
            if (mat) {
                dr_pill(&dc, 40, 134, 100, 34, !yes ? T->acc : off);
                dr_pill(&dc, 180, 134, 100, 34, yes ? T->warn : off);
            } else {
                gfx_rect(&b, 40, 134, 100, 34, !yes ? T->acc : off);
                gfx_rect(&b, 180, 134, 100, 34, yes ? T->warn : off);
            }
            gfx_text(&b, &F->m, 66, 157, "HAYIR", !yes ? T->bg : T->fg, !yes ? T->acc : off);
            gfx_text(&b, &F->m, 214, 157, "EVET", yes ? T->bg : T->fg, yes ? T->warn : off);
            gfx_text(&b, &F->s, 20, 214, "HOLD/NCV:Sec  V:Onayla  mA:Evet", T->dim, T->bg);
            lcd_rect(0, y, LCD_W, BAND_H, band_px, LCD_W);
        }
    }
}

// sel: 0 = Oyunlar klasörü, k > 0 = ekran görüntüsü slots[k-1]. Liste her zaman en az 1 satırdır.
void gallery_run(const ui_t *u, uint16_t *band_px) {
    beep_set(false); // Menü tuş bipi asılı kalmasın!
    uint8_t slots[W25Q_SS_SLOTS];
    uint8_t count = w25q_ss_list(slots);
    uint8_t sel = 0;
    bool preview = false;
    bool dirty = true;
    bool long_done = false;
    char nm[16];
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
            uint8_t rows = (uint8_t)(count + 1u);
            if (down & GK_AUTO) return;
            if (down & GK_HOLD) { sel = (uint8_t)((sel + rows - 1u) % rows); quick_beep(u->set.buzzer != 0, 15); dirty = true; }
            if (down & GK_NCV)  { sel = (uint8_t)((sel + 1u) % rows); quick_beep(u->set.buzzer != 0, 15); dirty = true; }
            if (down & GK_V) {
                if (sel == 0) {
                    console_run(u, band_px);
                    while (keys_raw()) sys_feed();
                    ks = (keys_t){0}; // console AUTO/POWER ile çıktı; gallery bunu yeni basış saymasın
                } else {
                    preview = true; quick_beep(u->set.buzzer != 0, 15);
                }
                dirty = true;
            }
            if (sel > 0 && (down & GK_A) && (fmt_slot_name(nm, slots[sel - 1u]), dirty = true, confirm_delete(u, band_px, nm))) {
                if (w25q_delete_slot(slots[sel - 1u])) {
                    count = w25q_ss_list(slots);
                    if (sel > count) sel = count;
                    quick_beep(u->set.buzzer != 0, 45);
                    dirty = true;
                }
            }
            if (sel > 0 && count > 0 && (ks.down & GK_HOLD) && held >= 1000u && !long_done) {
                long_done = true;
                if (confirm_delete(u, band_px, "TUM EKRAN GORUNTULERI")) {
                    w25q_delete_all();
                    count = 0; sel = 0;
                    quick_beep(u->set.buzzer != 0, 80);
                }
                dirty = true;
            }
        } else {
            // Önizlemede sel ekran görüntüsü satırıdır: 1..count
            if (down & GK_AUTO) { preview = false; quick_beep(u->set.buzzer != 0, 15); dirty = true; }
            else if (down & GK_A) { sel = (uint8_t)((sel - 1u + count - 1u) % count + 1u); quick_beep(u->set.buzzer != 0, 12); dirty = true; }
            else if (down & GK_V) { sel = (uint8_t)(sel % count + 1u); quick_beep(u->set.buzzer != 0, 12); dirty = true; }
            else if ((down & GK_HOLD) && (fmt_slot_name(nm, slots[sel - 1u]), dirty = true, confirm_delete(u, band_px, nm))) {
                if (w25q_delete_slot(slots[sel - 1u])) {
                    count = w25q_ss_list(slots);
                    quick_beep(u->set.buzzer != 0, 45);
                    if (count == 0) { sel = 0; preview = false; }
                    else if (sel > count) sel = count;
                    dirty = true;
                }
            }
        }

        if (dirty) {
            dirty = false;
            if (preview) draw_preview(u, band_px, slots[sel - 1u], (uint8_t)(sel - 1u), count);
            else draw_ss_list(u, band_px, slots, count, sel);
        }
    }
}

// ---- 2. V + POWER AÇILIŞ KONSOLU: Ayrı Retro Oyun Modu (NES + VOLT-DOOM) ----
enum { C_NES = 0, C_DEMO = 1, C_DOOM = 2 };
typedef struct { uint8_t kind, slot; uint32_t size; char label[18]; } con_item_t;

static uint8_t build_console_items(con_item_t out[W25Q_NES_SLOTS + 2]) {
    uint8_t n = 0;
    w25q_nes_entry_t ntbl[W25Q_NES_SLOTS];
    w25q_nes_load_table(ntbl);
    for (uint8_t i = 0; i < W25Q_NES_SLOTS; i++) {
        if (ntbl[i].used && ntbl[i].size >= 16400u) {
            out[n].kind = C_NES;
            out[n].slot = i;
            out[n].size = ntbl[i].size;
            fmt_fat11(out[n].label, ntbl[i].name);
            n++;
        }
    }
    out[n].kind = C_DOOM; out[n].slot = 0; out[n].size = 0;
    memcpy(out[n].label, "VOLT-DOOM 3D", 13); n++;
    out[n].kind = C_DEMO; out[n].slot = 0; out[n].size = (uint32_t)nes_builtin_rom_len;
    memcpy(out[n].label, "NES DEMO", 9); n++;
    return n;
}

static void draw_console(const ui_t *u, uint16_t *band_px, const con_item_t *items, uint8_t count, uint8_t sel) {
    const theme_t *T = &themes[u->set.theme < THEME_N ? u->set.theme : 0];
    const fontset_t *F = &fontsets[u->set.font < FONT_N ? u->set.font : 0];
    enum { VIS = 6, ROW_H = 24 };
    int first = 0;
    if (sel >= VIS) first = sel - VIS + 1;
    if (count > VIS && first > count - VIS) first = count - VIS;
    if (first < 0) first = 0;

    for (int y = 0; y < LCD_H; y += BAND_H) {
        sys_feed();
        band_t b = {band_px, y, BAND_H};
        dc_t dc = {u, &b, T, F, 0}; // dr_pill yalnızca d->b ve d->u'yu kullanır
        bool mat = dr_material(&dc);
        gfx_rect(&b, 0, 0, LCD_W, LCD_H, T->bg);
        gfx_rect(&b, 0, 0, LCD_W, 30, T->pan);
        gfx_rect(&b, 0, 30, LCD_W, 1, T->acc);
        gfx_text(&b, &F->m, 12, 21, "OPEN-DMT99 KONSOL", T->acc, T->pan);

        for (int r = 0; r < VIS && first + r < count; r++) {
            int i = first + r;
            int top = 36 + r * ROW_H;
            bool is_sel = (i == sel);
            uint16_t bg = is_sel ? (mat ? T->sf2 : T->pan) : T->bg;
            if (is_sel && mat) dr_pill(&dc, 4, top + 1, 306, ROW_H - 2, T->sf2);
            else if (is_sel) {
                gfx_rect(&b, 0, top, 314, ROW_H, T->pan);
                gfx_rect(&b, 0, top, 3, ROW_H, T->acc);
            }
            const char *tag = items[i].kind == C_NES ? "NES" : items[i].kind == C_DOOM ? "3D" : "DEMO";
            gfx_text(&b, &F->m, 14, top + 17, items[i].label, is_sel ? T->fg : T->dim, bg);
            gfx_text(&b, &F->s, 268, top + 16, tag, is_sel ? T->acc : T->dim, bg);
        }
        // Alt iki satır: hem menü hem NES tuş rehberi
        uint16_t pc = mat ? T->sf1 : T->pan; // Material: alt panel düz dolgu, ayırıcı çizgisi yok
        gfx_rect(&b, 0, 192, LCD_W, 48, pc);
        if (!mat) gfx_rect(&b, 0, 192, LCD_W, 1, T->line);
        gfx_text(&b, &F->s, 8, 209, "V:Oyna  mA:Sil  AUTO/PWR:Geri", T->fg, pc);
        gfx_text(&b, &F->s, 8, 229, "NES: AUTO=A  AUTO+HOLD=START  +NCV=B", T->dim, pc);
        lcd_rect(0, y, LCD_W, BAND_H, band_px, LCD_W);
    }
}

void console_run(const ui_t *u, uint16_t *band_px) {
    beep_set(false);
    con_item_t items[W25Q_NES_SLOTS + 2];
    uint8_t count = build_console_items(items);
    uint8_t sel = 0;
    bool dirty = true;
    keys_t ks = {0};

    while (keys_raw()) sys_feed();

    link_reset_pad();
    uint8_t prev_rpad = 0;
    for (;;) {
        uint32_t t = now_ms();
        sys_feed();
        uint8_t rpad = link_poll_pad();
        uint8_t rdown = rpad & (uint8_t)~prev_rpad;
        prev_rpad = rpad;
        uint8_t down = keys_step(&ks, keys_raw(), t);
        if (rdown & (1u << 4)) down |= GK_HOLD;
        if (rdown & (1u << 5)) down |= GK_NCV;
        if (rdown & ((1u << 0) | (1u << 3))) down |= GK_V;
        if (down & (GK_POWER | GK_AUTO)) return;
        if (down & GK_HOLD) { sel = (uint8_t)((sel + count - 1u) % count); quick_beep(u->set.buzzer != 0, 15); dirty = true; }
        if (down & GK_NCV)  { sel = (uint8_t)((sel + 1u) % count); quick_beep(u->set.buzzer != 0, 15); dirty = true; }
        if (down & GK_V) {
            quick_beep(u->set.buzzer != 0, 15);
            if (items[sel].kind == C_DOOM) {
                voltdoom_run(band_px, u->set.buzzer != 0);
            } else if (items[sel].kind == C_DEMO) {
                run_nes_emulator(band_px, 0, 0, true, u->set.buzzer != 0);
            } else {
                if (stage_nes_to_xip(u, band_px, items[sel].slot, items[sel].size)) {
                    run_nes_emulator(band_px, (const uint8_t *)NES_XIP_BASE, items[sel].size, false, u->set.buzzer != 0);
                } else {
                    show_loading(u, band_px, "GECERSIZ / BOZUK ROM!");
                    for (uint32_t wt = now_ms(); now_ms() - wt < 1000u; ) sys_feed();
                }
            }
            dirty = true;
        }
        if ((down & GK_A) && items[sel].kind == C_NES && (dirty = true, confirm_delete(u, band_px, items[sel].label))) {
            if (w25q_nes_delete_slot(items[sel].slot)) {
                count = build_console_items(items);
                if (sel >= count && count > 0) sel = (uint8_t)(count - 1u);
                quick_beep(u->set.buzzer != 0, 45);
                dirty = true;
            }
        }
        if (dirty) {
            dirty = false;
            draw_console(u, band_px, items, count, sel);
        }
    }
}
