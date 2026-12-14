// SPDX-License-Identifier: GPL-3.0-or-later
#include "gallery.h"
#include "hw.h"
#include "sys.h"
#include "w25q.h"
#include "../ui/fonts.h"
#include "../ui/gfx.h"
#include "../ui/theme.h"
#include <string.h>

enum { GK_AUTO = 1, GK_V = 2, GK_NCV = 4, GK_HOLD = 8, GK_A = 16, GK_POWER = 32 };

static void fmt_slot_name(char out[16], uint8_t slot) {
    uint32_t num = (uint32_t)slot + 1u;
    memcpy(out, "SHOT_000.BMP", 13);
    out[5] = (char)('0' + (num / 100u) % 10u);
    out[6] = (char)('0' + (num / 10u) % 10u);
    out[7] = (char)('0' + num % 10u);
}

static char *put_u8(char *p, uint8_t v) {
    if (v >= 10) *p++ = (char)('0' + (v / 10) % 10);
    *p++ = (char)('0' + v % 10);
    *p = 0;
    return p;
}

static void draw_list(const ui_t *u, uint16_t *band_px, const uint8_t *slots, uint8_t count, uint8_t sel) {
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
    int first = 0;
    if (sel >= VIS) first = sel - VIS + 1;
    if (count > VIS && first > count - VIS) first = count - VIS;
    if (first < 0) first = 0;

    for (int y = 0; y < LCD_H; y += BAND_H) {
        sys_feed();
        band_t b = {band_px, y, BAND_H};
        gfx_rect(&b, 0, 0, LCD_W, LCD_H, T->bg);
        // Üst başlık
        gfx_rect(&b, 0, 0, LCD_W, 30, T->pan);
        gfx_rect(&b, 0, 30, LCD_W, 1, T->line);
        gfx_text(&b, &F->m, 12, 21, hdr, T->acc, T->pan);

        if (count == 0) {
            gfx_text(&b, &F->m, 54, 110, "Kayitli ekran goruntusu yok", T->dim, T->bg);
            gfx_text(&b, &F->s, 52, 134, "Olcumde NCV uzun bas: SS al", T->acc, T->bg);
        } else {
            for (int r = 0; r < VIS && first + r < count; r++) {
                int i = first + r;
                int top = 36 + r * ROW_H;
                bool is_sel = (i == sel);
                uint16_t bg = is_sel ? T->pan : T->bg;
                if (is_sel) {
                    gfx_rect(&b, 0, top, 314, ROW_H, T->pan);
                    gfx_rect(&b, 0, top, 3, ROW_H, T->acc);
                }
                fmt_slot_name(name, slots[i]);
                gfx_text(&b, &F->m, 14, top + 17, name, is_sel ? T->fg : T->dim, bg);
                gfx_text(&b, &F->s, 250, top + 16, "150 KB", is_sel ? T->acc : T->dim, bg);
            }
            if (count > VIS) {
                int track_h = VIS * ROW_H;
                int thumb_h = (track_h * VIS) / count;
                int thumb_y = 36 + ((track_h - thumb_h) * first) / (count - VIS);
                gfx_rect(&b, 316, 36, 2, track_h, T->pan);
                gfx_rect(&b, 316, thumb_y, 2, thumb_h, T->acc);
            }
        }
        // Alt tuş rehberi
        gfx_rect(&b, 0, 214, LCD_W, 26, T->pan);
        gfx_rect(&b, 0, 214, LCD_W, 1, T->line);
        gfx_text(&b, &F->s, 8, 231,
                 count ? "V:Gor  mA:Sil  HOLD(1s):Tum  AUTO:Cik" : "AUTO / POWER: Ayarlara don",
                 T->dim, T->pan);
        lcd_rect(0, y, LCD_W, BAND_H, band_px, LCD_W);
    }
}

static void draw_preview(const ui_t *u, uint16_t *band_px, uint8_t slot, uint8_t idx, uint8_t count) {
    const theme_t *T = &themes[u->set.theme < THEME_N ? u->set.theme : 0];
    const fontset_t *F = &fontsets[u->set.font < FONT_N ? u->set.font : 0];
    uint32_t base = W25Q_SS_BASE + (uint32_t)slot * W25Q_SS_STRIDE + 70u; // 70 B BMP başlığını atla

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
            // İlk bandın üst 20 pikseline kompakt bilgi + tuş şeridi bindir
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
    uint8_t slots[W25Q_SS_SLOTS];
    uint8_t count = w25q_ss_list(slots);
    uint8_t sel = 0;
    bool preview = false;
    bool dirty = true;
    bool long_done = false;
    keys_t ks = {0};

    // Girişte basılı kalan tuşun bırakılmasını bekle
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
                    preview = true;
                    quick_beep(u->set.buzzer != 0, 15);
                    dirty = true;
                }
                if (down & GK_A) {
                    // Seçili dosyayı sil
                    if (w25q_delete_slot(slots[sel])) {
                        count = w25q_ss_list(slots);
                        if (sel >= count && count > 0) sel = (uint8_t)(count - 1u);
                        quick_beep(u->set.buzzer != 0, 45);
                        dirty = true;
                    }
                }
                if ((ks.down & GK_HOLD) && held >= 1000u && !long_done) {
                    // HOLD 1 sn uzun bas: tümünü sil
                    long_done = true;
                    w25q_delete_all();
                    count = 0; sel = 0;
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
                sel = (uint8_t)((sel + count - 1u) % count);
                quick_beep(u->set.buzzer != 0, 12);
                dirty = true;
            } else if (down & GK_V) {
                sel = (uint8_t)((sel + 1u) % count);
                quick_beep(u->set.buzzer != 0, 12);
                dirty = true;
            } else if (down & GK_HOLD) {
                if (w25q_delete_slot(slots[sel])) {
                    count = w25q_ss_list(slots);
                    quick_beep(u->set.buzzer != 0, 45);
                    if (count == 0) { sel = 0; preview = false; }
                    else if (sel >= count) sel = (uint8_t)(count - 1u);
                    dirty = true;
                }
            }
        }

        if (dirty) {
            dirty = false;
            if (preview && count > 0) draw_preview(u, band_px, slots[sel], sel, count);
            else draw_list(u, band_px, slots, count, sel);
        }
    }
}
