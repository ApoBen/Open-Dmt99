// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui.h"
#include "lang.h"
#include "theme.h"
#include "fonts.h"
#include <string.h>

// Veri yok ya da bayat mı?
static bool stale(const ui_t *u, uint32_t now) {
    return !u->have || u->r.st == RD_NONE || (uint32_t)(now - u->t_rd) > UI_STALE_MS;
}

// Kademeden bağımsız değer: value * 10^(4 - decimals)
static int64_t to4(const reading_t *r) {
    int64_t v = r->value;
    for (int i = r->decimals; i < 4; i++) v *= 10;
    return v;
}

// En yakına yuvarlar (yarım sıfırdan uzağa), stdio yok
static void fmt(int64_t v4, int dec, char out[12]) {
    char t[24];
    int i = 23, k;
    uint64_t p = 1, a = v4 < 0 ? (uint64_t)0 - (uint64_t)v4 : (uint64_t)v4, r;
    if (dec < 0) dec = 0;
    if (dec > 4) dec = 4;
    for (k = dec; k < 4; k++) p *= 10;
    r = a = (a + p / 2) / p;
    t[i] = 0;
    for (k = 0; k <= dec || a; k++) {
        if (k == dec && dec) t[--i] = '.';
        t[--i] = (char)('0' + a % 10);
        a /= 10;
    }
    if (v4 < 0 && r) t[--i] = '-'; // yuvarlanan 0 ise eksi yok
    for (k = 0; k < 11 && t[i]; k++) out[k] = t[i++];
    out[k] = 0;
}

void ui_fmt4(int32_t v4, int decimals, char out[12]) { fmt(v4, decimals, out); }

void ui_init(ui_t *u, const settings_t *s) {
    memset(u, 0, sizeof *u);
    u->set = *s;
    u->screen = SCR_MAIN;
}

void ui_feed(ui_t *u, const reading_t *r, uint32_t now) {
    if (u->screen == SCR_CHARGE) return;
    if (r->st == RD_NONE) { u->r.st = RD_NONE; return; }
    bool chg = !u->have || r->mode != u->r.mode || r->unit != u->r.unit;
    bool busy = r->st == RD_BUSY && (u->r.st != RD_BUSY || r->mode != u->r.mode || stale(u, now));
    if (chg) { u->n = 0; u->sum4 = 0; u->min4 = u->max4 = 0; u->nhist = 0; }
    u->r = *r;
    u->have = true;
    u->t_rd = now;
    u->set.last_mode = r->automode ? MD_AUTO : r->mode;
    if (busy) u->t_busy = now;
    if (r->st != RD_OK) return;
    int32_t v4 = (int32_t)to4(r);
    if (u->n == 0 || v4 < u->min4) u->min4 = v4;
    if (u->n == 0 || v4 > u->max4) u->max4 = v4;
    u->n++;
    u->sum4 += v4;
    if (u->nhist == 0 || (uint32_t)(now - u->t_hist) >= 1000) { // saniyede bir
        if (u->nhist == UI_HIST) {
            memmove(u->hist, u->hist + 1, sizeof u->hist - sizeof u->hist[0]);
            u->nhist--;
        }
        u->hist[u->nhist++] = v4;
        u->t_hist = now;
    }
}

void ui_charging(ui_t *u, bool on) {
    if (on || u->screen == SCR_CHARGE) {
        u->screen = on ? SCR_CHARGE : SCR_MAIN;
        u->have = false;
    }
}

static uint8_t wrap(uint8_t v, int d, int n) { return (uint8_t)((v + d + n) % n); }

// Seçili ayarı değiştirir
static void change(settings_t *s, int sel, int d) {
    static const uint8_t off[4] = {0, 5, 15, 30};
    int i = 0, b = s->brightness + 10 * d;
    switch (sel) {
    case MI_LANG: s->lang = wrap(s->lang, d, LANG_N); break;
    case MI_THEME: s->theme = wrap(s->theme, d, THEME_N); break;
    case MI_FONT: s->font = wrap(s->font, d, FONT_N); break;
    case MI_BRIGHT: s->brightness = (uint8_t)(b < 10 ? 10 : b > 100 ? 100 : b); break;
    case MI_OFF:
        while (i < 3 && off[i] != s->off_min) i++;
        s->off_min = off[wrap((uint8_t)i, d, 4)];
        break;
    case MI_START: s->start_last = !s->start_last; break;
    case MI_SPLASH: s->splash = wrap(s->splash, d, SPLASH_N); break;
    default: s->buzzer = !s->buzzer; break;
    }
}

bool ui_key(ui_t *u, int key) {
    if (u->screen == SCR_CHARGE) return false;
    if (u->screen != SCR_MENU) {
        if (key == KEY_LEFT || key == KEY_RIGHT) u->screen = u->screen == SCR_MAIN ? SCR_GRAPH : SCR_MAIN;
        else if (key == KEY_OK) { u->screen = SCR_MENU; u->sel = 0; }
        return false;
    }
    if (key == KEY_UP) u->sel = wrap(u->sel, -1, MI_N);
    else if (key == KEY_DOWN) u->sel = wrap(u->sel, 1, MI_N);
    else if (key == KEY_OK) u->screen = SCR_MAIN;
    else if (key == KEY_LEFT || key == KEY_RIGHT) {
        settings_t old = u->set;
        change(&u->set, u->sel, key == KEY_RIGHT ? 1 : -1);
        return memcmp(&old, &u->set, sizeof old) != 0;
    }
    return false;
}

int ui_busy(const ui_t *u, uint32_t now) {
    if (stale(u, now) || u->r.st != RD_BUSY) return -1;
    return (int)((uint32_t)(now - u->t_busy) / 1000);
}

bool ui_short(const ui_t *u, uint32_t now) {
    if (stale(u, now) || u->r.st != RD_OK || u->r.mode != MD_DIODE) return false;
    int64_t v = to4(&u->r);
    if (v < 0) v = -v;
    return (u->r.unit == UN_V && v < 500) || (u->r.unit == UN_MV && v < 500000);
}

void ui_value(const ui_t *u, uint32_t now, char out[12]) {
    if (stale(u, now) || u->r.st == RD_BUSY) strcpy(out, "----");
    else if (u->r.st == RD_OL) strcpy(out, "OL");
    else fmt(to4(&u->r), u->r.decimals, out);
}

const char *ui_unit(int unit) {
    static const char *const n[UN_N] = {"", "V", "mV", "A", "mA", "µA", "Ω", "kΩ", "MΩ", "nF", "µF", "mF", "Hz", "kHz", "MHz", "%", "°C", "°F"};
    return unit >= 0 && unit < UN_N ? n[unit] : "";
}
