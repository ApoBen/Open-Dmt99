// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef UI_H
#define UI_H
#include "gfx.h"
#include "settings.h"
// STR_MODE_AUTO + MD_* ile aynı sıra
enum { MD_AUTO, MD_VDC, MD_VAC, MD_ADC, MD_AAC, MD_RES, MD_CONT, MD_DIODE, MD_CAP, MD_FREQ, MD_DUTY, MD_TEMP, MD_NCV, MD_LIVE, MD_N };
enum { UN_NONE, UN_V, UN_MV, UN_A, UN_MA, UN_UA, UN_OHM, UN_KOHM, UN_MOHM, UN_NF, UN_UF, UN_MF, UN_HZ, UN_KHZ, UN_MHZ, UN_PCT, UN_C, UN_F, UN_N };
// RD_BUSY: çip çalışıyor ve mod belli, ama henüz sayı yok (ör. büyük kondansatör)
typedef enum { RD_NONE, RD_OK, RD_OL, RD_BUSY } rd_state_t;
typedef struct {
    rd_state_t st;
    int32_t value;             // 12.35 -> value 1235, decimals 2
    uint8_t decimals;          // 0..4
    uint8_t mode, unit;        // MD_*, UN_*
    bool autorange, hold;
    bool automode;             // cihaz modu kendi seçiyor; mode algılanan moddur
} reading_t;
enum { SCR_MAIN, SCR_GRAPH, SCR_MENU, SCR_CHARGE, SCR_INFO };
enum { KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_OK };
enum { MI_LANG, MI_THEME, MI_STYLE, MI_FONT, MI_BRIGHT, MI_OFF, MI_START, MI_SPLASH, MI_BUZZER, MI_VIEW, MI_RES_CODE, MI_AHOLD, MI_WIFI, MI_BLE, MI_GALLERY, MI_GAMES, MI_INFO, MI_N };
#define UI_HIST 60
#define UI_STALE_MS 2000
// v4: kademeden bağımsız değer = value * 10^(4 - decimals)
typedef struct {
    settings_t set;
    uint8_t screen, sel, battery; // battery: yüzde
    bool have;                    // en az bir ölçüm geldi
    reading_t r;
    uint32_t t_rd, t_hist, t_busy; // t_busy: kesintisiz RD_BUSY başlangıcı
    uint32_t n;                   // istatistikteki RD_OK sayısı
    int32_t min4, max4;
    int64_t sum4;
    int32_t hist[UI_HIST];        // v4, en eskisi [0]
    uint8_t nhist;
    reading_t cap_hold;           // kapasitede son anlamlı okuma (prob çekilince soluk tutulur)
    bool have_cap_hold;
    bool rel_on;                  // REL (bağıl ölçüm) aktif
    int32_t rel_base4;            // REL referans değeri (v4)
    uint8_t rel_mode, rel_unit;   // REL'in alındığı mod ve birim
    int64_t charge_uas;           // akım modlarında işaretli yük (µA·s)
    uint32_t t_charge;            // son yük entegrasyon zamanı
    uint8_t ahold_st;             // 0: kapalı, 1: bekliyor (armed), 2: kilitli (latched)
    uint8_t ahold_cnt;            // 0: yok, 1: kararlı süre sayılıyor, 3/4: kilitlendi
    uint32_t ahold_t0;            // kararlılığın başladığı an (ms)
    int32_t ahold_prev4;          // önceki örnek (v4)
    reading_t ahold_val;          // otomatik tutulan değer
} ui_t;

// MD_LIVE: RD_OK ve value > 0 ise canlı uç algılandı.
// ui_state.c
void ui_init(ui_t *u, const settings_t *s);
void ui_feed(ui_t *u, const reading_t *r, uint32_t now_ms);
void ui_charging(ui_t *u, bool on);
bool ui_key(ui_t *u, int key);    // true: ayar değişti, kaydedilmeli
bool ui_remote(ui_t *u, uint8_t key, uint8_t val); // uzaktan ayar komutu; true: kabul edildi, kaydedilmeli
int ui_busy(const ui_t *u, uint32_t now_ms);  // kaç saniyedir ölçüyor; ölçmüyorsa veya veri bayatsa -1
bool ui_short(const ui_t *u, uint32_t now_ms);
bool ui_hv(const ui_t *u, uint32_t now_ms);                         // yüksek voltaj uyarısı (>=60V DC / >=30V AC)
void ui_rel_toggle(ui_t *u, uint32_t now_ms);                       // REL (bağıl ölçüm) aç/kapat
void ui_ahold_set(ui_t *u, bool on);                                // Auto-HOLD aç/kapat
bool ui_ahold_feed(ui_t *u, const reading_t *r, uint32_t now_ms);                    // yeni kilit yakalandıysa true döner
void ui_charge_fmt(const ui_t *u, char out[12]);                    // mAh yük sayacı biçimlendirme
void ui_value(const ui_t *u, uint32_t now_ms, char out[12]);        // "12.35", "OL", "----"
bool ui_latched(const ui_t *u, uint32_t now_ms);                    // kapasitede eski değer soluk tutuluyor mu?
void ui_latched_fmt(const ui_t *u, char out[12]);                   // tutulan kapasite değeri
void ui_fmt4(int32_t v4, int decimals, char out[12]);               // en yakına yuvarlar
const char *ui_unit(int unit);
// ui_draw.c
void ui_draw(const ui_t *u, band_t *b, uint32_t now_ms);
// ui_splash.c: ms açılıştan beri geçen süre; 600 ms sonra tamamdır
void ui_splash(const ui_t *u, band_t *b, uint32_t ms);
#endif
