// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw.h"

#ifndef FW_VER
#define FW_VER "0.5.0"
#endif
#ifndef FW_GIT
#define FW_GIT "dev"
#endif

// İşaretsiz tamsayıyı ondalık yazar (stdio yok), bitiş işaretçisini verir
static char *u32(char *o, uint32_t v) {
    char t[10];
    int n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n) *o++ = t[--n];
    return o;
}

static void kv(const dc_t *d, int y, const char *k, const char *v) {
    const theme_t *T = d->t;
    gfx_text(d->b, &d->f->s, 102, y, k, T->acc, T->bg);
    gfx_text(d->b, &d->f->s, 142, y, v, T->fg, T->bg);
}

// 19x22 kalkan ve dalga amblemi (4x4 piksel -> 76x88, x = 12..88)
static void draw_emblem(const dc_t *d) {
    static const char *const art[22] = {
        "...AAAAAAAAAAAAA...",
        "..APPPPPPPPPPPPPA..",
        ".APPPPPPPPPPPPPPPA.",
        "APPPPPPPPPPPPPPPPPA",
        "APPPPPPPPPPPPPPPPPA",
        "APPPPPPFFPPPPPPPPPA",
        "APPPPPFFFFPPPPPPPPA",
        "APPPPFFPPFFPPPPPPPA",
        "APPPPFFPPFFPPPPPPPA",
        "APFFFFPPPPFFPPPPPPA",
        "APPPPPPPPPFFPPFFFPA",
        "APPPPPPPPPFFPFFPPPA",
        "APPPPPPPPPPFFFFPPPA",
        "APPPPPPPPPPPFFPPPPA",
        "APPPPPPPPPPPPPPPPPA",
        ".APPPPPPPPPPPPPPPA.",
        "..APPPPPPPPPPPPPA..",
        "...APPPPPPPPPPPA...",
        "....APPPPPPPPPA....",
        ".....APPPPPPPA.....",
        "......APPPPPA......",
        ".......AAAAA.......",
    };
    const theme_t *T = d->t;
    for (int r = 0; r < 22; r++) {
        for (int c = 0; c < 19; c++) {
            char ch = art[r][c];
            if (ch == '.') continue;
            uint16_t col = ch == 'A' ? T->acc : ch == 'F' ? T->fg : T->pan;
            gfx_rect(d->b, 12 + c * 4, 38 + r * 4, 4, 4, col);
        }
    }
    // 6 renkli Fastfetch palet şeridi
    const uint16_t sw[6] = {T->bg, T->pan, T->dim, T->fg, T->acc, T->warn};
    gfx_rect(d->b, 13, 143, 74, 14, T->line);
    for (int i = 0; i < 6; i++) gfx_rect(d->b, 14 + i * 12, 144, 12, 12, sw[i]);
}

void scr_info(const dc_t *d) {
    const theme_t *T = d->t;
    const settings_t *s = &d->u->set;
    char bat[8], up[24], *p;

    draw_emblem(d);
    if (dr_material(d)) dr_card(d, 96, 28, 220, 172, T->sf1);

    gfx_text(d->b, &d->f->m, 102, 42, "Open-DMT99", T->acc, T->bg);
    gfx_rect(d->b, 102, 48, 208, 1, T->line);

    kv(d, 64, "Ver", FW_VER " (" FW_GIT ")");
    kv(d, 84, "MCU", "CH32V303 144MHz");
    kv(d, 104, "Mem", "32K RAM / 256K");
    kv(d, 124, "Net", s->wifi_en && s->ble_en ? "Wi-Fi + BLE" : s->wifi_en ? "Wi-Fi" : s->ble_en ? "BLE" : S(STR_OFF));

    uint32_t bp = d->u->battery > 100 ? 100 : d->u->battery;
    p = u32(bat, bp);
    *p++ = '%';
    *p = 0;
    kv(d, 144, "Bat", bat);

    uint32_t sec = d->now / 1000;
    p = u32(up, sec / 60);
    *p++ = 'm';
    *p++ = ' ';
    p = u32(p, sec % 60);
    *p++ = 's';
    *p = 0;
    kv(d, 164, "Up", up);

    gfx_text(d->b, &d->f->s, 102, 184, "UI", T->acc, T->bg);
    int x = gfx_text(d->b, &d->f->s, 142, 184, S(STR_THEME_NAVY + s->theme), T->fg, T->bg);
    x = gfx_text(d->b, &d->f->s, x, 184, " / ", T->dim, T->bg);
    gfx_text(d->b, &d->f->s, x, 184, S(STR_VIEW_MAIN + s->view), T->fg, T->bg);

    dr_mid(d, &d->f->s, 160, 230, S(STR_INFO_BACK), T->dim, T->bg);
}
