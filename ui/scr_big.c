// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw.h"

// Alt satır etiketi: x metnin sol kenarı (Material'de hap bu kenarın 8 px solunda); alert: uyarı rengi
static void big_tag(const dc_t *d, int x, int id, bool alert) {
    if (dr_material(d)) dr_tag(d, &d->f->m, x, 232, S(id), alert);
    else gfx_text(d->b, &d->f->m, x, 232, S(id), alert ? d->t->warn : d->t->acc, d->t->bg);
}

// Büyük ölçüm: değer yatay ve dikey ortalı, birimi altında; alt satır kip durumunu gösterir.
void scr_big(const dc_t *d) {
    const theme_t *T = d->t;
    const fontset_t *F = d->f;
    const ui_t *u = d->u;
    char buf[12];
    const char *unit;
    uint16_t fg, ufg;
    if (dr_material(d)) dr_card(d, 2, 36, 316, 176, T->sf1);
    dr_head(d, 14, 25, 14, T->bg);
    dr_value_parts(d, buf, &unit, &fg, &ufg);
    // Eksi xl ile, geri kalan rakamlar big ile; "----" ölçüm yazısı olduğundan negatif sayılmaz
    bool neg = buf[0] == '-' && buf[1] != '-';
    const char *digits = neg ? buf + 1 : buf;
    int mw = neg ? gfx_text_w(&F->xl, "-") : 0;
    int dt, dh, mt, mh, ut, uh;
    gfx_glyph_box(&F->big, '8', &dt, &dh);   // rakam tepesi ve yüksekliği
    gfx_glyph_box(&F->xl, '-', &mt, &mh);
    gfx_glyph_box(&F->l, 'V', &ut, &uh);     // birim büyük harf yüksekliği
    // Rakam + 10 px boşluk + birim bloğu 36..212 arasında dikey ortalı
    int top = (36 + 212 - dh - 10 - ut) / 2, base = top + dt;
    int w = mw + gfx_text_w(&F->big, digits), x = 160 - w / 2;
    if (x < 2) x = 2;
    if (neg) gfx_text(d->b, &F->xl, x, base - dt + dh / 2 + mt - mh / 2, "-", fg, T->bg); // eksi, rakam ortasına hizalı
    gfx_text(d->b, &F->big, x + mw, base, digits, fg, T->bg);
    if (*unit) dr_mid(d, &F->l, 160, top + dh + 10 + ut, unit, ufg, T->bg);
    // Alt satır: kısa devre (SHORT) ve dr_head ile aynı öncelikteki durum (HV, Oto-Tut, REL, HOLD) yan yana, ortalı
    if (u->have) {
        bool hv = ui_hv(u, d->now), sh = ui_short(u, d->now);
        int id = hv ? STR_HV : u->ahold_st ? STR_AHOLD : u->rel_on ? STR_REL : u->r.hold ? STR_HOLD : -1;
        int pad = dr_material(d) ? 16 : 0;           // Material hap: metnin iki yanında 8 px
        int ws = sh ? gfx_text_w(&F->m, S(STR_SHORT)) + pad : 0;
        int wi = id >= 0 ? gfx_text_w(&F->m, S(id)) + pad : 0;
        int gap = ws && wi ? 12 : 0;
        int x = 160 - (ws + gap + wi) / 2;
        if (sh) big_tag(d, x + pad / 2, STR_SHORT, true);
        if (id >= 0) big_tag(d, x + ws + gap + pad / 2, id, hv);
    }
}
