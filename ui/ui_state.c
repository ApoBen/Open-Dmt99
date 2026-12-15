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

// Kapasitede probun kendi kaçak sığasını (~<0.5 nF) ayırır
static bool cap_nonzero(const reading_t *r) {
    if (r->st != RD_OK || r->mode != MD_CAP) return false;
    if (r->unit == UN_UF || r->unit == UN_MF) return r->value > 0;
    return r->unit == UN_NF && to4(r) >= 5000;
}

void ui_feed(ui_t *u, const reading_t *r, uint32_t now) {
    if (u->screen == SCR_CHARGE) return;
    if (r->st == RD_NONE) {
        u->r.st = RD_NONE;
        if (r->automode) { u->r.mode = MD_AUTO; u->r.unit = UN_NONE; u->r.automode = true; }
        return;
    }
    bool chg = !u->have || r->mode != u->r.mode || r->unit != u->r.unit;
    bool busy = r->st == RD_BUSY && (u->r.st != RD_BUSY || r->mode != u->r.mode || stale(u, now));
    if (chg) {
        u->n = 0; u->sum4 = 0; u->min4 = u->max4 = 0; u->nhist = 0;
        if (!u->have || r->mode != u->r.mode) {
            u->charge_uas = 0; u->t_charge = 0;
            if (u->ahold_st) { u->ahold_st = 1; u->ahold_cnt = 0; }
        }
        if (u->rel_on && (r->mode != u->rel_mode || r->unit != u->rel_unit)) u->rel_on = false;
    }
    if (r->mode != MD_CAP || r->st == RD_BUSY) u->have_cap_hold = false;
    if (cap_nonzero(r)) { u->cap_hold = *r; u->have_cap_hold = true; }
    u->r = *r;
    u->have = true;
    u->t_rd = now;
    u->set.last_mode = r->automode ? MD_AUTO : r->mode;
    if (busy) u->t_busy = now;
    if (r->st != RD_OK) return;
    // Akım modlarında işaretli yük entegrasyonu (µA·s)
    if (r->mode == MD_ADC || r->mode == MD_AAC) {
        if (u->t_charge && (uint32_t)(now - u->t_charge) <= UI_STALE_MS) {
            int64_t dt = (uint32_t)(now - u->t_charge);
            int64_t ua = to4(r); // v4: value * 10^(4-dec)
            if (r->unit == UN_A) ua = ua * 100;       // 1 A = 1e6 µA, v4 = 1e4 -> *100
            else if (r->unit == UN_MA) ua = ua / 10;  // 1 mA = 1e3 µA, v4 = 1e4 -> /10
            else if (r->unit == UN_UA) ua = ua / 10000;
            else ua = 0;
            u->charge_uas += (ua * dt) / 1000;
        }
        u->t_charge = now;
    }
    int32_t v4 = (int32_t)to4(r);
    if (u->rel_on && r->mode == u->rel_mode && r->unit == u->rel_unit) v4 -= u->rel_base4;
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
        u->have_cap_hold = false;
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
    case MI_STYLE: s->style = wrap(s->style, d, STYLE_N); break;
    case MI_FONT: s->font = wrap(s->font, d, FONT_N); break;
    case MI_BRIGHT: s->brightness = (uint8_t)(b < 10 ? 10 : b > 100 ? 100 : b); break;
    case MI_OFF:
        while (i < 3 && off[i] != s->off_min) i++;
        s->off_min = off[wrap((uint8_t)i, d, 4)];
        break;
    case MI_START: s->start_last = !s->start_last; break;
    case MI_SPLASH: s->splash = wrap(s->splash, d, SPLASH_N); break;
    case MI_BUZZER: s->buzzer = !s->buzzer; break;
    case MI_VIEW: s->view = wrap(s->view, d, VIEW_N); break;
    case MI_RES_CODE: s->res_code = !s->res_code; break;
    case MI_AHOLD: s->ahold_s = (uint8_t)(wrap((uint8_t)(s->ahold_s - 1), d, 5) + 1); break;
    case MI_WIFI: s->wifi_en = !s->wifi_en; break;
    case MI_BLE: s->ble_en = !s->ble_en; break;
    default: break;
    }
}

bool ui_key(ui_t *u, int key) {
    if (u->screen == SCR_CHARGE) return false;
    if (u->screen == SCR_INFO) {
        (void)key;
        u->screen = SCR_MENU;
        return false;
    }
    if (u->screen != SCR_MENU) {
        if (key == KEY_LEFT || key == KEY_RIGHT) u->screen = u->screen == SCR_MAIN ? SCR_GRAPH : SCR_MAIN;
        else if (key == KEY_OK) { u->screen = SCR_MENU; u->sel = 0; }
        return false;
    }
    if (key == KEY_UP) u->sel = wrap(u->sel, -1, MI_N);
    else if (key == KEY_DOWN) u->sel = wrap(u->sel, 1, MI_N);
    else if (key == KEY_OK) u->screen = SCR_MAIN;
    else if (key == KEY_LEFT || key == KEY_RIGHT) {
        if (u->sel == MI_INFO) { u->screen = SCR_INFO; return false; }
        if (u->sel == MI_GALLERY || u->sel == MI_GAMES) return false;
        settings_t old = u->set;
        change(&u->set, u->sel, key == KEY_RIGHT ? 1 : -1);
        return memcmp(&old, &u->set, sizeof old) != 0;
    }
    return false;
}

// Uzaktan komut: yalnızca ayar anahtarları. Mod (1), parlaklık (3) ve tut/REL (6) donanım veya
// main.c durumu gerektirdiği için hw/main.c'de kalır. true: ayar kabul edildi (kaydet, yeniden çiz).
bool ui_remote(ui_t *u, uint8_t key, uint8_t val) {
    settings_t *s = &u->set;
    if (key == 2 && val < THEME_N) s->theme = val;
    else if (key == 4) s->buzzer = val ? 1 : 0;
    else if (key == 5) s->wifi_en = val ? 1 : 0;
    else if (key == 7 && val < 2) s->lang = val;
    else if (key == 8 && val < 2) s->font = val;
    else if (key == 9 && (val == 0 || val == 5 || val == 15 || val == 30)) s->off_min = val;
    else if (key == 10) s->start_last = val ? 1 : 0;
    else if (key == 11 && val < SPLASH_N) s->splash = val;
    else if (key == 12 && val < VIEW_N) s->view = val;
    else if (key == 13) s->ble_en = val ? 1 : 0;
    else if (key == 14 && val >= 1 && val <= 5) s->ahold_s = val;
    else if (key == 15 && val < STYLE_N) s->style = val;
    else return false;
    return true;
}

int ui_busy(const ui_t *u, uint32_t now) {
    if (stale(u, now) || u->r.st != RD_BUSY) return -1;
    return (int)((uint32_t)(now - u->t_busy) / 1000);
}

bool ui_short(const ui_t *u, uint32_t now) {
    if (stale(u, now) || u->r.st != RD_OK || (u->r.mode != MD_DIODE && u->r.mode != MD_CONT)) return false;
    int64_t v = to4(&u->r);
    if (v < 0) v = -v;
    return (u->r.unit == UN_V && v < 500) || (u->r.unit == UN_MV && v < 500000) || (u->r.unit == UN_OHM && v < 500000);
}

bool ui_hv(const ui_t *u, uint32_t now) {
    if (stale(u, now) || u->r.st != RD_OK) return false;
    if (u->r.mode != MD_VDC && u->r.mode != MD_VAC) return false;
    int64_t v = to4(&u->r);
    if (v < 0) v = -v;
    int64_t lim_v = u->r.mode == MD_VAC ? 30 : 60; // IEC 61010 / OpenOSC eşikleri: 30 V AC, 60 V DC
    if (u->r.unit == UN_V) return v >= lim_v * 10000;
    if (u->r.unit == UN_MV) return v >= lim_v * 10000000;
    return false;
}

void ui_rel_toggle(ui_t *u, uint32_t now) {
    if (u->rel_on) {
        u->rel_on = false;
        u->n = 0; u->sum4 = 0; u->min4 = u->max4 = 0; u->nhist = 0;
        return;
    }
    if (stale(u, now) || u->r.st != RD_OK) return;
    u->rel_on = true;
    u->rel_base4 = (int32_t)to4(&u->r);
    u->rel_mode = u->r.mode;
    u->rel_unit = u->r.unit;
    u->n = 0; u->sum4 = 0; u->min4 = u->max4 = 0; u->nhist = 0;
}

void ui_ahold_set(ui_t *u, bool on) {
    u->ahold_st = on ? 1 : 0;
    u->ahold_cnt = 0;
}

bool ui_ahold_feed(ui_t *u, const reading_t *r, uint32_t now) {
    if (!u->ahold_st) return false;
    if (r->st != RD_OK) { u->ahold_cnt = 0; return false; }
    int32_t v4 = (int32_t)to4(r);
    int32_t a = v4 < 0 ? -v4 : v4;
    // Çok küçük / sıfıra yakın değerleri (boşta prob) kilitleme (en az 50 sayım = 0.0050)
    if (a < 50) { u->ahold_cnt = 0; return false; }
    if (u->ahold_cnt == 0) {
        u->ahold_prev4 = v4;
        u->ahold_cnt = 1;
        u->ahold_t0 = now;
        return false;
    }
    int32_t diff = v4 > u->ahold_prev4 ? v4 - u->ahold_prev4 : u->ahold_prev4 - v4;
    int32_t tol = a / 100; // %1 veya en az 50 (0.005)
    if (tol < 50) tol = 50;
    if (diff <= tol) {
        u->ahold_prev4 = v4;
        if (u->ahold_cnt == 1 && now - u->ahold_t0 >= (uint32_t)u->set.ahold_s * 1000u) u->ahold_cnt = 3;
        if (u->ahold_cnt == 3) {
            bool changed = u->ahold_st != 2 || u->ahold_val.mode != r->mode ||
                           u->ahold_val.unit != r->unit ||
                           (to4(&u->ahold_val) > v4 ? to4(&u->ahold_val) - v4 : v4 - to4(&u->ahold_val)) > tol;
            u->ahold_val = *r;
            u->ahold_st = 2;
            u->ahold_cnt = 4; // aynı değerde tekrar tekrar biplemesin
            return changed;
        }
    } else {
        u->ahold_prev4 = v4;
        u->ahold_cnt = 1;
        u->ahold_t0 = now;
    }
    return false;
}

void ui_charge_fmt(const ui_t *u, char out[12]) {
    // charge_uas (µA·s) -> mAh * 10000 (v4 biçimi: 1 mAh = 3,600,000 µA·s)
    int64_t v4 = (u->charge_uas * 10) / 3600; // 1 mAh -> 10000
    int64_t a = v4 < 0 ? -v4 : v4;
    int dec = a >= 1000000 ? 1 : 2;
    fmt(v4, dec, out);
}

void ui_value(const ui_t *u, uint32_t now, char out[12]) {
    if (u->ahold_st == 2) {
        int64_t v4 = to4(&u->ahold_val);
        if (u->rel_on && u->ahold_val.mode == u->rel_mode && u->ahold_val.unit == u->rel_unit) v4 -= u->rel_base4;
        fmt(v4, u->ahold_val.decimals, out);
        return;
    }
    if (stale(u, now) || u->r.st == RD_BUSY) strcpy(out, "----");
    else if (u->r.st == RD_OL) strcpy(out, "OL");
    else {
        int64_t v4 = to4(&u->r);
        if (u->rel_on && u->r.mode == u->rel_mode && u->r.unit == u->rel_unit) v4 -= u->rel_base4;
        fmt(v4, u->r.decimals, out);
    }
}

bool ui_latched(const ui_t *u, uint32_t now) {
    if (!u->have_cap_hold || u->r.mode != MD_CAP) return false;
    if (stale(u, now)) return true;
    if (u->r.st == RD_BUSY) return false;
    return !cap_nonzero(&u->r);
}

void ui_latched_fmt(const ui_t *u, char out[12]) {
    fmt(to4(&u->cap_hold), u->cap_hold.decimals, out);
}

const char *ui_unit(int unit) {
    static const char *const n[UN_N] = {"", "V", "mV", "A", "mA", "µA", "Ω", "kΩ", "MΩ", "nF", "µF", "mF", "Hz", "kHz", "MHz", "%", "°C", "°F"};
    return unit >= 0 && unit < UN_N ? n[unit] : "";
}
