// SPDX-License-Identifier: GPL-3.0-or-later
// Arayüzü bilgisayarda çizer: build/shots/*.ppm. PNG'ye tools/shots.py çevirir.
#include "../ui/ui.h"
#include <stdio.h>

static void save(void (*draw)(const ui_t *, band_t *, uint32_t), const ui_t *u, const char *lang, const char *name, uint32_t now) {
    char path[96];
    snprintf(path, sizeof path, "build/shots/%s-%s.ppm", lang, name);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return; }
    fprintf(f, "P6 %d %d 255\n", LCD_W, LCD_H);
    static uint16_t px[LCD_W * BAND_H];
    for (int y = 0; y < LCD_H; y += BAND_H) {
        band_t b = {px, y, BAND_H};
        draw(u, &b, now);
        for (int i = 0; i < LCD_W * BAND_H; i++) {
            int r = px[i] >> 11, g = px[i] >> 5 & 63, bl = px[i] & 31;
            fputc(r << 3 | r >> 2, f); fputc(g << 2 | g >> 4, f); fputc(bl << 3 | bl >> 2, f);
        }
    }
    fclose(f);
}
int main(void) {
    static const char *const langs[] = {"tr", "en"}, *const themes[] = {"lacivert", "kagit", "turuncu", "yesil"}, *const fonts[] = {"walcf", "daecer"};
    for (int l = 0; l < 2; l++)
        for (int t = 0; t < 4; t++)
            for (int f = 0; f < 2; f++) {
                settings_t s; settings_default(&s);
                s.lang = (uint8_t)l; s.theme = (uint8_t)t; s.font = (uint8_t)f;
                ui_t u; ui_init(&u, &s); u.battery = 82;
                uint32_t now = 0;
                for (int i = 0; i < 70; i++) { // örnek sinyal: yavaş dalga
                    int w = i % 24 < 12 ? i % 24 : 24 - i % 24;
                    reading_t r = {RD_OK, 1228 + w + i % 3, 2, MD_VDC, UN_V, true, false, false};
                    ui_feed(&u, &r, now += 1000);
                }
                char n[48];
#define SHOT(id) snprintf(n, sizeof n, "%s-%s-%s", themes[t], fonts[f], id), save(ui_draw, &u, langs[l], n, now)
                for (int k = 0; k < 2; k++) { // açılış ekranları
                    u.set.splash = (uint8_t)k; snprintf(n, sizeof n, "%s-%s-0-acilis%d", themes[t], fonts[f], k + 1); save(ui_splash, &u, langs[l], n, 600);
                }
                u.set.splash = SPLASH_GOKTURK;
                SHOT("1-ana"); u.screen = SCR_GRAPH; SHOT("2-grafik"); u.screen = SCR_MENU; u.sel = MI_THEME; SHOT("3-ayar");
                u.screen = SCR_MAIN;
                reading_t d = {RD_OK, 2, 3, MD_DIODE, UN_V, false, false, false}; ui_feed(&u, &d, now); SHOT("4-kisa");
                d = (reading_t){RD_OK, 1, 0, MD_LIVE, UN_NONE, false, false, false}; ui_feed(&u, &d, now); SHOT("5-canli");
                ui_charging(&u, true); SHOT("6-sarj");
            }
}
