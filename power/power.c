// SPDX-License-Identifier: GPL-3.0-or-later
#include "power.h"

// Değer ref'ten eşiği aşacak kadar saptı mı? (int64 ile taşma olmaz)
static bool moved(int32_t value, int32_t ref) {
    int64_t d = (int64_t)value - (int64_t)ref;
    int64_t a = ref < 0 ? -(int64_t)ref : (int64_t)ref;
    if (d < 0) d = -d;
    return d > a / 50 + 50;
}

power_level_t power_step(power_t *p, const power_in_t *in, uint32_t now_ms) {
    bool act = !p->started || in->key || in->alert || in->charging
            || in->mode != p->mode || in->valid != p->valid
            || (in->valid && moved(in->value, p->ref));
    if (act) { // etkinlik: durumu güncelle
        p->started = true;
        p->t_active = now_ms;
        p->mode = in->mode;
        p->valid = in->valid;
        p->ref = in->value;
        return PW_FULL;
    }
    uint32_t el = now_ms - p->t_active; // uint32 farkı taşmaya dayanıklı
    if (in->off_min != 0 && el >= (uint32_t)in->off_min * 60000u) return PW_OFF;
    if (in->dim_s != 0 && el >= (uint32_t)in->dim_s * 1000u) return PW_DIM;
    return PW_FULL;
}
