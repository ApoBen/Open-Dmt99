// SPDX-License-Identifier: GPL-3.0-or-later
#include "../ui/ui.h"
#include "../ui/theme.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static ui_t u;
static char t[12];
static reading_t rd(int v, int d, int m, int un) { return (reading_t){RD_OK, v, (uint8_t)d, (uint8_t)m, (uint8_t)un, true, false, false}; }
static void feed(reading_t r, uint32_t now) { ui_feed(&u, &r, now); }
static void val(uint32_t now, const char *w) { ui_value(&u, now, t); if (strcmp(t, w)) { printf("beklenen %s gelen %s\n", w, t); assert(0); } }
static void fmt(int32_t v, int d, const char *w) { ui_fmt4(v, d, t); if (strcmp(t, w)) { printf("beklenen %s gelen %s\n", w, t); assert(0); } }
int main(void) {
    settings_t s; settings_default(&s); ui_init(&u, &s);
    assert(u.screen == SCR_MAIN); val(0, "----");
    fmt(123500, 2, "12.35"); fmt(-20, 3, "-0.002"); fmt(123456, 2, "12.35"); fmt(-123456, 2, "-12.35"); fmt(99990000, 0, "9999");
    fmt(0, 1, "0.0"); fmt(-4, 3, "0.000"); fmt(5, 3, "0.001"); fmt(1234, 4, "0.1234"); fmt(-9999000, 1, "-999.9");

    feed(rd(9990, 3, MD_VDC, UN_V), 1000); val(1000, "9.990"); val(3000, "9.990"); val(3001, "----");
    feed(rd(1001, 2, MD_VDC, UN_V), 2000); // kademe değişti: 10.01 V, istatistik sürer
    assert(u.n == 2 && u.min4 == 99900 && u.max4 == 100100 && u.sum4 == 200000);
    reading_t ol = rd(0, 2, MD_VDC, UN_V); ol.st = RD_OL; feed(ol, 2100); val(2100, "OL");
    reading_t no = ol; no.st = RD_NONE; feed(no, 2200); val(2200, "----");
    assert(u.n == 2 && u.min4 == 99900 && u.max4 == 100100);
    feed(rd(500, 1, MD_VDC, UN_MV), 2300); assert(u.n == 1 && u.min4 == 500000 && u.max4 == 500000); // birim değişti
    feed(rd(500, 1, MD_VAC, UN_MV), 2400); assert(u.n == 1);                                           // mod değişti
    assert(u.set.last_mode == MD_VAC);
    // auto mod: algılanan mod değil, "auto" hatırlanır
    reading_t au = rd(1, 0, MD_RES, UN_OHM); au.automode = true; feed(au, 2500); assert(u.set.last_mode == MD_AUTO && u.r.mode == MD_RES && u.n == 1);
    // çip ölçerken: sayı yok ama mod ve süre belli, istatistiğe girmez
    reading_t bz = rd(0, 0, MD_CAP, UN_UF); bz.st = RD_BUSY;
    assert(ui_busy(&u, 2500) == -1); feed(bz, 3000); val(3000, "----");
    assert(u.r.mode == MD_CAP && u.n == 0 && u.nhist == 0 && ui_busy(&u, 3000) == 0);
    for (uint32_t k = 3500; k <= 8000; k += 500) feed(bz, k);
    assert(ui_busy(&u, 8100) == 5 && ui_busy(&u, 10001) == -1);
    feed(bz, 12000); assert(ui_busy(&u, 12000) == 0); // veri kesilip geldiyse baştan sayar
    feed(rd(470, 0, MD_CAP, UN_UF), 12500); val(12500, "470"); assert(u.n == 1 && ui_busy(&u, 12500) == -1 && !ui_latched(&u, 12500));
    // prob çekilince (0.00 nF veya bayat) kapasite son anlamlı değeri soluk tutar
    feed(rd(12, 2, MD_CAP, UN_NF), 12800); assert(ui_latched(&u, 12800));
    ui_latched_fmt(&u, t); assert(!strcmp(t, "470"));
    feed(bz, 13000); assert(!ui_latched(&u, 13000)); // yeni ölçüm başlayınca eski tutulan silinir
    // zaman sayacı sarması
    feed(rd(1, 0, MD_VDC, UN_V), 0xFFFFFF00u); val(0x00000100u, "1"); val(0x00001000u, "----");

    // grafik: saniyede bir, en çok 60, mod değişince sıfır
    ui_init(&u, &s);
    for (int i = 0; i < 700; i++) feed(rd(i, 0, MD_VDC, UN_V), 1000u + (uint32_t)i * 100);
    assert(u.nhist == 60 && u.hist[59] == 690 * 10000 && u.hist[58] == 680 * 10000 && u.hist[0] == 100 * 10000);
    feed(rd(5, 0, MD_RES, UN_OHM), 100000); assert(u.nhist == 1 && u.hist[0] == 50000);

    // kısa devre: yalnızca diyotta, |V| < 0.050
    feed(rd(49, 3, MD_DIODE, UN_V), 200000); assert(ui_short(&u, 200000)); assert(!ui_short(&u, 202001));
    feed(rd(50, 3, MD_DIODE, UN_V), 200100); assert(!ui_short(&u, 200100));
    feed(rd(-49, 3, MD_DIODE, UN_V), 200200); assert(ui_short(&u, 200200));
    feed(rd(499, 1, MD_DIODE, UN_MV), 200300); assert(ui_short(&u, 200300));
    feed(rd(500, 1, MD_DIODE, UN_MV), 200400); assert(!ui_short(&u, 200400));
    ol.mode = MD_DIODE; feed(ol, 200500); assert(!ui_short(&u, 200500));
    feed(rd(0, 3, MD_VDC, UN_V), 200600); assert(!ui_short(&u, 200600));

    // tuşlar
    ui_init(&u, &s);
    assert(!ui_key(&u, KEY_RIGHT) && u.screen == SCR_GRAPH); assert(!ui_key(&u, KEY_LEFT) && u.screen == SCR_MAIN);
    assert(!ui_key(&u, KEY_UP) && u.screen == SCR_MAIN);
    assert(!ui_key(&u, KEY_OK) && u.screen == SCR_MENU && u.sel == 0);
    assert(ui_key(&u, KEY_RIGHT) && u.set.lang == 1); assert(ui_key(&u, KEY_RIGHT) && u.set.lang == 0);
    assert(!ui_key(&u, KEY_DOWN) && u.sel == MI_THEME); assert(ui_key(&u, KEY_LEFT) && u.set.theme == THEME_N - 1); ui_key(&u, KEY_RIGHT); assert(u.set.theme == 0);
    ui_key(&u, KEY_DOWN); assert(u.sel == MI_STYLE && ui_key(&u, KEY_RIGHT) && u.set.style == 1 && ui_key(&u, KEY_RIGHT) && u.set.style == 0);
    ui_key(&u, KEY_DOWN); assert(ui_key(&u, KEY_RIGHT) && u.set.font == 1);
    ui_key(&u, KEY_DOWN); for (int i = 0; i < 3; i++) assert(ui_key(&u, KEY_RIGHT));
    assert(u.set.brightness == 100 && !ui_key(&u, KEY_RIGHT) && u.set.brightness == 100); // sonda durur
    for (int i = 0; i < 9; i++) assert(ui_key(&u, KEY_LEFT));
    assert(u.set.brightness == 10 && !ui_key(&u, KEY_LEFT));
    ui_key(&u, KEY_DOWN); ui_key(&u, KEY_RIGHT); assert(u.set.off_min == 30); ui_key(&u, KEY_RIGHT); assert(u.set.off_min == 0); ui_key(&u, KEY_LEFT); assert(u.set.off_min == 30);
    ui_key(&u, KEY_DOWN); ui_key(&u, KEY_LEFT); assert(u.set.start_last == 0);
    ui_key(&u, KEY_DOWN); assert(u.sel == MI_SPLASH && ui_key(&u, KEY_LEFT) && u.set.splash == SPLASH_CUSTOM && ui_key(&u, KEY_RIGHT) && u.set.splash == 0);
    ui_key(&u, KEY_DOWN); ui_key(&u, KEY_LEFT); assert(u.sel == MI_BUZZER && u.set.buzzer == 0);
    ui_key(&u, KEY_DOWN); assert(u.sel == MI_VIEW && ui_key(&u, KEY_RIGHT) && u.set.view == VIEW_LIST && ui_key(&u, KEY_RIGHT) && u.set.view == VIEW_GRAPH && ui_key(&u, KEY_RIGHT) && u.set.view == VIEW_BIG && ui_key(&u, KEY_RIGHT) && u.set.view == VIEW_MAIN);
    ui_key(&u, KEY_DOWN); assert(u.sel == MI_RES_CODE && ui_key(&u, KEY_RIGHT) && u.set.res_code == 1 && ui_key(&u, KEY_LEFT) && u.set.res_code == 0);
    ui_key(&u, KEY_DOWN); assert(u.sel == MI_AHOLD && u.set.ahold_s == 1 && ui_key(&u, KEY_RIGHT) && u.set.ahold_s == 2 && ui_key(&u, KEY_LEFT) && ui_key(&u, KEY_LEFT) && u.set.ahold_s == 5 && ui_key(&u, KEY_RIGHT) && u.set.ahold_s == 1);
    ui_key(&u, KEY_DOWN); assert(u.sel == MI_WIFI && ui_key(&u, KEY_LEFT) && u.set.wifi_en == 0 && ui_key(&u, KEY_RIGHT) && u.set.wifi_en == 1);
    ui_key(&u, KEY_DOWN); assert(u.sel == MI_BLE && ui_key(&u, KEY_LEFT) && u.set.ble_en == 0 && ui_key(&u, KEY_RIGHT) && u.set.ble_en == 1);
    ui_key(&u, KEY_DOWN); assert(u.sel == MI_GALLERY);
    ui_key(&u, KEY_DOWN); assert(u.sel == MI_GAMES);
    ui_key(&u, KEY_DOWN); assert(u.sel == MI_INFO);
    assert(!ui_key(&u, KEY_RIGHT) && u.screen == SCR_INFO);
    assert(!ui_key(&u, KEY_OK) && u.screen == SCR_MENU && u.sel == MI_INFO);
    assert(!ui_key(&u, KEY_LEFT) && u.screen == SCR_INFO);
    assert(!ui_key(&u, KEY_UP) && u.screen == SCR_MENU && u.sel == MI_INFO);
    ui_key(&u, KEY_DOWN); assert(u.sel == 0); ui_key(&u, KEY_UP); assert(u.sel == MI_INFO);
    assert(!ui_key(&u, KEY_OK) && u.screen == SCR_MAIN);
    uint8_t b[SETTINGS_SIZE]; settings_t o; settings_pack(&u.set, b); assert(settings_unpack(&o, b));

    // şarj: ölçüm yok sayılır, tuşlar kilitli, çıkınca eski değer gösterilmez
    feed(rd(5, 0, MD_VDC, UN_V), 1000); ui_charging(&u, true); assert(u.screen == SCR_CHARGE);
    feed(rd(7, 0, MD_VDC, UN_V), 1100); assert(u.r.value != 7); val(1100, "----");
    assert(!ui_key(&u, KEY_OK) && u.screen == SCR_CHARGE);
    ui_charging(&u, false); assert(u.screen == SCR_MAIN); val(1100, "----");
    ui_key(&u, KEY_OK); ui_charging(&u, false); assert(u.screen == SCR_MENU); // şarjda değilken çağrı ekranı bozmaz
    for (int i = 0; i < UN_N; i++) assert(ui_unit(i));
    assert(!strcmp(ui_unit(UN_NONE), "") && !strcmp(ui_unit(UN_KOHM), "kΩ") && !strcmp(ui_unit(UN_UA), "µA") && !strcmp(ui_unit(UN_F), "°F"));

    // yüksek voltaj uyarısı (HV!): >= 60 V DC, >= 30 V AC
    ui_init(&u, &s);
    feed(rd(599, 1, MD_VDC, UN_V), 1000); assert(!ui_hv(&u, 1000));
    feed(rd(600, 1, MD_VDC, UN_V), 1100); assert(ui_hv(&u, 1100));
    feed(rd(299, 1, MD_VAC, UN_V), 1200); assert(!ui_hv(&u, 1200));
    feed(rd(300, 1, MD_VAC, UN_V), 1300); assert(ui_hv(&u, 1300));

    // REL (bağıl ölçüm)
    ui_init(&u, &s);
    feed(rd(1000, 2, MD_VDC, UN_V), 1000); // 10.00 V
    ui_rel_toggle(&u, 1000); assert(u.rel_on); val(1000, "0.00");
    feed(rd(1235, 2, MD_VDC, UN_V), 1100); val(1100, "2.35");
    ui_rel_toggle(&u, 1100); assert(!u.rel_on); val(1100, "12.35");

    // mAh yük sayacı: 1.000 A x 3600 ms = 1.00 mAh
    ui_init(&u, &s);
    feed(rd(1000, 3, MD_ADC, UN_A), 1000);
    feed(rd(1000, 3, MD_ADC, UN_A), 2000);
    feed(rd(1000, 3, MD_ADC, UN_A), 3000);
    feed(rd(1000, 3, MD_ADC, UN_A), 4000);
    feed(rd(1000, 3, MD_ADC, UN_A), 4600);
    ui_charge_fmt(&u, t); assert(!strcmp(t, "1.00"));

    // Auto-HOLD: 3 kararlı örnekte kilitler, prob çekilince (OL/bayat) kilitli değeri tutar
    ui_init(&u, &s);
    ui_ahold_set(&u, true); assert(u.ahold_st == 1);
    reading_t r5 = rd(500, 2, MD_VDC, UN_V); // 5.00 V
    feed(r5, 4900);
    assert(!ui_ahold_feed(&u, &r5, 4900));
    assert(!ui_ahold_feed(&u, &r5, 5400)); // varsayılan 1 sn dolmadı
    assert(ui_ahold_feed(&u, &r5, 5900) && u.ahold_st == 2); // 1 sn kararlı: kilitlendi
    assert(!ui_ahold_feed(&u, &r5, 6000)); // aynı değerde tekrar biplemez
    ol.mode = MD_VDC; feed(ol, 5000); val(5000, "5.00"); // prob çekilince 5.00 V tutulur
    reading_t r12 = rd(1200, 2, MD_VDC, UN_V); // 12.00 V yeni ölçüm
    assert(!ui_ahold_feed(&u, &r12, 6100) && !ui_ahold_feed(&u, &r12, 6600) && ui_ahold_feed(&u, &r12, 7100));
    val(5500, "12.00");
    ui_ahold_set(&u, true); u.set.ahold_s = 3; feed(r5, 8000);
    assert(!ui_ahold_feed(&u, &r5, 8000) && !ui_ahold_feed(&u, &r5, 10900) && ui_ahold_feed(&u, &r5, 11000)); // 3 sn ayarı
    ui_ahold_set(&u, false); assert(u.ahold_st == 0);

    // uzaktan komut: bilinmeyen görünüm/tema yok sayılır, stil ve Büyük görünüm ayarlanır
    ui_init(&u, &s);
    assert(!ui_remote(&u, 12, 7) && u.set.view == s.view);
    assert(ui_remote(&u, 12, VIEW_BIG) && u.set.view == VIEW_BIG);
    assert(ui_remote(&u, 15, 1) && u.set.style == 1);
    assert(!ui_remote(&u, 15, STYLE_N) && u.set.style == 1);
    assert(!ui_remote(&u, 2, THEME_N) && u.set.theme == s.theme);
    assert(ui_remote(&u, 14, 3) && u.set.ahold_s == 3 && !ui_remote(&u, 14, 0));
    assert(!ui_remote(&u, 1, 0) && !ui_remote(&u, 6, 1) && !ui_remote(&u, 3, 50)); // main.c'de kalan anahtarlar
    puts("test_state OK");
}
