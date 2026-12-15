// SPDX-License-Identifier: GPL-3.0-or-later
#include "smart.h"

bool smart_feed(smart_t *s, const reading_t *in, uint32_t now_ms, reading_t *out) {
    if (in->st == RD_NONE) return false;
    if (!in->automode) { *s = (smart_t){0}; *out = *in; return true; }

    // Otomatik modda <= 5 V AC tek prob 50 Hz kuplaj gürültüsüdür:
    // AC'deyken prob bırakılıp ~1.3 V'a düşünce boşta (RD_NONE) durumuna dön, değilse yoksay.
    if (in->mode == MD_VAC && in->st == RD_OK && (in->unit == UN_V || in->unit == UN_MV)) {
        int64_t v = in->value < 0 ? -(int64_t)in->value : (int64_t)in->value;
        int64_t lim = in->unit == UN_MV ? 5000 : 5;
        for (uint8_t i = 0; i < in->decimals; i++) lim *= 10;
        if (v <= lim) {
            if (s->have && s->mode == MD_VAC) {
                *s = (smart_t){0};
                *out = (reading_t){.st = RD_NONE, .mode = MD_AUTO, .automode = true};
                return true;
            }
            s->cand = MD_N;
            return false;
        }
    }

    // otomatik modda şüpheli geçişleri izle
    bool is_r = in->mode == MD_RES;
    bool is_v = in->mode == MD_VDC || in->mode == MD_VAC;
    if (s->have) {
        bool was_r = s->last == MD_RES;
        bool was_v = s->last == MD_VDC || s->last == MD_VAC;
        if ((is_r && was_v) || (is_v && was_r)) {
            if (s->flipped && now_ms - s->t_flip < 2000) { s->doubtful = true; s->t_doubt = now_ms; }
            s->flipped = true; s->t_flip = now_ms;
        }
    }
    if (is_r && in->st == RD_OK) {
        int64_t ohm = in->value;
        if (in->unit == UN_KOHM) ohm *= 1000;
        else if (in->unit == UN_MOHM) ohm *= 1000000;
        for (uint8_t i = 0; i < 4 - in->decimals; i++) ohm *= 10;
        if (s->have_ohm) {
            int64_t diff = ohm > s->ohm4 ? ohm - s->ohm4 : s->ohm4 - ohm;
            if (diff * 5 > s->ohm4) { s->doubtful = true; s->t_doubt = now_ms; }
        }
        s->ohm4 = ohm; s->have_ohm = true;
    } else {
        s->have_ohm = false;
    }
    if (s->doubtful && now_ms - s->t_doubt >= 2000) s->doubtful = false;
    s->last = in->mode;

    // kabul koşulları
    if (!s->have || in->mode == s->mode || in->mode == s->cand) {
        *out = *in; s->mode = in->mode; s->cand = MD_N; s->have = true; return true;
    }
    if (in->mode == MD_VDC || in->mode == MD_VAC) {
        bool ok_v = in->st == RD_OL;
        if (in->st == RD_OK && (in->unit == UN_V || in->unit == UN_MV)) {
            int64_t v = in->value < 0 ? -(int64_t)in->value : (int64_t)in->value;
            // DC > 1 V hemen geçer; AC tek prob 50 Hz kuplaj gürültüsünü (~3.9 V) elemek için > 10 V ister.
            int64_t thresh = in->mode == MD_VAC ? 10 : 1;
            int64_t lim = in->unit == UN_MV ? thresh * 1000 : thresh;
            for (uint8_t i = 0; i < in->decimals; i++) lim *= 10;
            ok_v = v > lim;
        }
        if (ok_v) { *out = *in; s->mode = in->mode; s->cand = MD_N; s->have = true; return true; }
    }
    s->cand = in->mode; return false;
}