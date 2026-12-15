// SPDX-License-Identifier: GPL-3.0-or-later
#include "cont.h"
#include <stdint.h>

// Diyot gerilimi mV olarak ohm yerine kullanılır: çipin akımı yaklaşık 1 mA varsayıldı.
// shortcut: gerçek akım ölçülmedi; cihazda ölçülünce eşik düzeltilecek

// Direnci Ohm cinsinden int64'ye cevir: value * unit_mult / 10^decimals
// Karsilastirma: value * unit_mult < esik * 10^decimals
static bool is_low(const reading_t *r) {
    int64_t v = r->value < 0 ? 0 : r->value;
    int64_t f = 1;
    for (int i = 0; i < r->decimals; i++) f *= 10;
    if (r->unit == UN_KOHM || r->unit == UN_V) return v * 1000 < 30 * f;
    if (r->unit == UN_MOHM) return v * 1000000 < 30 * f;
    return v < 30 * f;
}

static bool is_high(const reading_t *r) {
    int64_t v = r->value < 0 ? 0 : r->value;
    int64_t f = 1;
    for (int i = 0; i < r->decimals; i++) f *= 10;
    if (r->unit == UN_KOHM || r->unit == UN_V) return v * 1000 > 50 * f;
    if (r->unit == UN_MOHM) return v * 1000000 > 50 * f;
    return v > 50 * f;
}

bool cont_feed(cont_t *c, const reading_t *r, uint32_t now) {
    c->t_rx = now;
    bool valid = r->st == RD_OK && (r->mode == MD_RES || r->mode == MD_CONT || (r->mode == MD_DIODE && (r->unit == UN_V || r->unit == UN_MV)));
    bool low = valid && is_low(r);
    bool high = !valid || is_high(r);
    
    if (low) {
        c->want_off = false;
        if (!c->on) { c->on = true; c->t_on = now; }
    } else if (high) {
        if (c->on && now - c->t_on >= 60) { c->on = false; c->want_off = false; }
        else if (c->on) { c->want_off = true; }
    }
    // middle: no change (want_off da korunur)
    return c->on;
}

bool cont_tick(cont_t *c, uint32_t now) {
    if (c->on && now - c->t_on >= 60 && (c->want_off || now - c->t_rx >= 1000)) {
        c->on = false;
        c->want_off = false;
    }
    return c->on;
}