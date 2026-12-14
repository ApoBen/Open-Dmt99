// SPDX-License-Identifier: GPL-3.0-or-later
#include "../meter/cont.h"
#include "../meter/packet.h"
#include "../meter/smart.h"
#include "../power/power.h"
#include "../ui/beep.h"
#include "../ui/theme.h"
#include "adc.h"
#include "gallery.h"
#include "hw.h"
#include "io.h"
#include "link.h"
#include "store.h"
#include "sys.h"
#include "usb_disk.h"
#include "w25q.h"
#include "../game/voltdoom.h"

enum { K_AUTO = 1, K_V = 2, K_NCV = 4, K_HOLD = 8, K_A = 16, K_POWER = 32 }; // keys_raw bitleri
enum { ID_OHM = 0x0B, ID_DIODE = 0x0E, ID_AUTO = 0x14, ID_CONT = 0x8E }; // ID_CONT: ASIC 0x0E tek-kademe hızlı süreklilik
static const uint8_t v_ids[] = {0x0C, 0x0D, 0x0B, 0x0E, ID_CONT, 0x0A}; // V=, V~, ohm, diyot, süreklilik, kapasite
static const uint8_t a_ids[] = {0x11, 0x10, 0x16, 0x15};             // mA=, A=, mA~, A~
static const uint8_t n_ids[] = {0x09, 0x13, 0x0F, 0x12};             // NCV, canlı uç, Hz, sıcaklık

static ui_t u;
static cont_t ct;
static smart_t sm;
static reading_t last;
static bool have_last, hold, cont_on;
static uint8_t mode, id = ID_AUTO, tries;
static uint32_t t_cmd, t_save;
static bool save_pending;
static struct { uint8_t n, b[13]; } q[8];
static uint8_t q_in, q_out;
static keys_t k;
static int pattern;
static uint32_t t_beep;
static bool live;
static uint8_t ev_down, ev_up; // ana döngünün henüz işlemediği tuşlar

static uint8_t wire_id(uint8_t x) { return x == ID_CONT ? ID_DIODE : x; }
static uint8_t id_to_mode(uint8_t x) { return x == ID_CONT ? MD_CONT : packet_mode(x); }
static uint8_t mode_to_id(uint8_t m) {
    switch (m) {
    case MD_VDC: return 0x0C;
    case MD_VAC: return 0x0D;
    case MD_RES: return 0x0B;
    case MD_DIODE: return 0x0E;
    case MD_CONT: return ID_CONT;
    case MD_CAP: return 0x0A;
    case MD_ADC: return 0x10;
    case MD_AAC: return 0x15;
    case MD_NCV: return 0x09;
    case MD_LIVE: return 0x13;
    case MD_FREQ: case MD_DUTY: return 0x0F;
    case MD_TEMP: return 0x12;
    default: return ID_AUTO;
    }
}
static void request(uint8_t next) {
    if (next == ID_AUTO && id == ID_AUTO && !tries && u.have) return; // zaten otomatikteyiz, ekranı karartma
    id = next;
    tries = 3;
    t_cmd = now_ms();
    hold = have_last = u.have = false;
    ct = (cont_t){0};
    sm = (smart_t){0};
    cont_on = false;
    u.r.mode = id_to_mode(id); // başlık çipin yanıtını beklemesin
    u.r.automode = id == ID_AUTO;
    u.set.last_mode = id == ID_AUTO ? MD_AUTO : u.r.mode;
    save_pending = true;
    t_save = t_cmd;
    u.n = u.nhist = 0; // eski modun istatistiği yeni modda görünmesin
    u.rel_on = false;
    u.charge_uas = 0;
    u.t_charge = 0;
    ui_ahold_set(&u, false);
    uart_command(wire_id(id));
}
static uint8_t next_of(const uint8_t *ids, int n) {
    for (int i = 0; i < n; i++) if (ids[i] == id) return ids[(i + 1) % n];
    return ids[0];
}
// Bantlar arasında da çağrılır: paket ve kısa basış kaçmaz, kısa devre sesi ekranı beklemez.
static void poll(void) {
    uint8_t before = k.down, down = keys_step(&k, keys_raw(), now_ms());
    ev_down |= down;
    if (down) { pattern = BEEP_KEY; t_beep = now_ms(); }
    ev_up |= before & (uint8_t)~k.down;
    uint8_t n = (uint8_t)uart_frame(q[q_in].b);
    uint32_t t = now_ms();
    if (n) {
        uint8_t m = mode;
        reading_t r;
        if (packet_read(q[q_in].b, n, &m, &r)) {
            if (id == ID_CONT && (r.mode == MD_DIODE || r.mode == MD_RES)) r.mode = MD_CONT;
            cont_on = cont_feed(&ct, &r, t);
        }
        else if (n >= 12 && q[q_in].b[0] == 0x5A && q[q_in].b[1] == 0xA5 && q[q_in].b[2] != 0xFD) {
            // boş / algılanmayan ekran paketi: problar ayrıldıysa zil 1 sn beklemesin
            reading_t none = {.st = RD_NONE};
            cont_on = cont_feed(&ct, &none, t);
        } else cont_on = cont_tick(&ct, t);
        q[q_in].n = n;
        if ((q_in + 1) % 8 != q_out) q_in = (q_in + 1) % 8;
    } else cont_on = cont_tick(&ct, t);
    // ASIC 0x0E (Diyot/Süreklilik) ve 0x14 (Otomatik) modlarında kısa devrede kendi buzzer'ını doğrudan sürüyor;
    // ayrıca ayrı Süreklilik modumuz olduğu için Direnç (0x0B) modunda da MCU buzzer'ı çakışmasın.
    if (wire_id(id) == ID_DIODE || id == ID_AUTO || id == ID_OHM) cont_on = false;
    static bool sounding; // ses süresi ekran çiziminden bağımsız
    bool s = u.set.buzzer && u.screen != SCR_CHARGE && (cont_on || (live && t / 100 % 2) || beep_on(&u.set, pattern, t - t_beep));
    if (s != sounding) beep_set(sounding = s);
    if (u.screen == SCR_CHARGE) usb_disk_poll();
}
static bool reading_is_hv(const reading_t *r) {
    if (r->st != RD_OK || (r->mode != MD_VDC && r->mode != MD_VAC)) return false;
    int64_t v = r->value < 0 ? -(int64_t)r->value : (int64_t)r->value;
    for (int i = r->decimals; i < 4; i++) v *= 10;
    int64_t lim = (r->mode == MD_VAC ? 30 : 60);
    if (r->unit == UN_V) return v >= lim * 10000;
    if (r->unit == UN_MV) return v >= lim * 10000000;
    return false;
}
static bool packets(void) {
    bool fed = false;
    for (; q_out != q_in; q_out = (q_out + 1) % 8) {
        const uint8_t *p = q[q_out].b;
        reading_t r;
        if (q[q_out].n == 10 && p[2] == 0xFD && p[3] == wire_id(id)) tries = 0; // çip modu onayladı
        if (!packet_read(p, q[q_out].n, &mode, &r) || u.screen == SCR_CHARGE) {
            // Otomatik modda ASIC boş/algılamasız ekran (----) yolladıysa önceki ölçümü (ör. 235 V) 2 sn bekletmeden anında temizle
            if (u.screen != SCR_CHARGE && id == ID_AUTO && !tries &&
                q[q_out].n >= 12 && p[0] == 0x5A && p[1] == 0xA5 && p[2] != 0xFD) {
                sm = (smart_t){0};
                if (!hold) {
                    last = (reading_t){.st = RD_NONE, .mode = MD_AUTO, .automode = true};
                    ui_feed(&u, &last, now_ms());
                    fed = true;
                }
            }
            continue;
        }
        if (id == ID_CONT && (r.mode == MD_DIODE || r.mode == MD_RES)) r.mode = MD_CONT;
        if (tries) {
            // çip zaten istenen modda ölçüm yolluyorsa 0xFD onayını beklemeden kabul et
            if ((id == ID_AUTO && r.automode) || (id != ID_AUTO && r.mode == id_to_mode(id))) tries = 0;
            else continue;
        }
        reading_t filt;
        if (!smart_feed(&sm, &r, now_ms(), &filt)) continue;
        // Güvenlik: HOLD veya Auto-HOLD açıkken canlı girişte tehlikeli gerilim (>=30V AC / >=60V DC)
        // algılanırsa kilidi anında bırak, gerçek HV değerini göster ve ikaz sesi ver!
        if (reading_is_hv(&filt) && (hold || u.ahold_st == 2)) {
            hold = false;
            ui_ahold_set(&u, false);
            pattern = BEEP_SHORT;
            t_beep = now_ms();
        }
        if (!hold) { last = filt; have_last = true; }
        if (ui_ahold_feed(&u, &filt, now_ms())) { pattern = BEEP_KEY; t_beep = now_ms(); }
        last.hold = hold;
        ui_feed(&u, &last, now_ms());
        fed = true;
    }
    if (tries && now_ms() - t_cmd >= 150) { // onay gelmedi: hızlıca yinele
        t_cmd = now_ms();
        if (--tries) uart_command(wire_id(id));
    }
    return fed;
}
static uint16_t band_px[LCD_W * BAND_H];
static bool force_redraw;
static void ss_border_flash(uint16_t col) {
    // Ekranın 4 kenarına 6 piksellik deklanşör çerçevesi çiz
    for (int i = 0; i < LCD_W * 6; i++) band_px[i] = col;
    lcd_rect(0, 0, LCD_W, 6, band_px, LCD_W);
    lcd_rect(0, LCD_H - 6, LCD_W, 6, band_px, LCD_W);
    for (int y = 6; y < LCD_H - 6; y += 6) {
        lcd_rect(0, y, 6, 6, band_px, LCD_W);
        lcd_rect(LCD_W - 6, y, 6, 6, band_px, LCD_W);
    }
}
static void draw(uint32_t splash_ms, bool splash) {
    // 20x24 piksel ince dilimler (16 sütun x 10 bant = 640 B RAM): yalnızca değişen hane/alan LCD'ye yazılır
    enum { TILES = 16, TILE_W = LCD_W / TILES };
    static uint32_t sent[LCD_H / BAND_H][TILES];
    if (force_redraw) {
        for (int r = 0; r < LCD_H / BAND_H; r++)
            for (int c = 0; c < TILES; c++) sent[r][c] = 0xDEADBEEFu;
        force_redraw = false;
    }
    uint32_t t = now_ms();
    for (int y = 0; y < LCD_H; y += BAND_H) {
        band_t b = {band_px, y, BAND_H};
        if (splash) ui_splash(&u, &b, splash_ms); else ui_draw(&u, &b, t);
        int row = y / BAND_H;
        bool ch[TILES] = {0};
        for (int i = 0; i < TILES; i++) {
            uint32_t h = 2166136261u;
            const uint16_t *p = band_px + i * TILE_W;
            for (int r = 0; r < BAND_H; r++, p += LCD_W)
                for (int c = 0; c < TILE_W; c++) h = (h ^ p[c]) * 16777619u;
            if (h != sent[row][i]) { sent[row][i] = h; ch[i] = true; }
        }
        for (int i = 0; i < TILES; ) {
            if (!ch[i]) { i++; continue; }
            int j = i + 1;
            while (j < TILES && ch[j]) j++;
            int x0 = i * TILE_W;
            lcd_rect(x0, y, (j - i) * TILE_W, BAND_H, band_px + x0, LCD_W);
            i = j;
        }
        poll();
        sys_feed();
        if (ev_down && !splash) return; // tuşa basıldı: yarım kareyi bırak, hemen işle
    }
}
static int menu_key(uint8_t k) {
    // tuşlar yön tuşu gibi dizili: HOLD üstte, NCV altta, mA solda, V sağda, AUTO ortada
    return k & K_HOLD ? KEY_UP : k & K_NCV ? KEY_DOWN : k & K_A ? KEY_LEFT : k & K_V ? KEY_RIGHT : k & K_AUTO ? KEY_OK : -1;
}

int main(void) {
    power_t pw = {0};
    settings_t set;
    sys_init();
    keys_init();
    wr(RCC_APB2, rd(RCC_APB2) | 4);
    pin_mode(PA, 8, M_FLOAT);
    pwm_init();
    lcd_init();
    uart_init();
    adc_init();
    w25q_init();
    link_init();
    store_load(&set);
    ui_init(&u, &set);
    u.battery = battery_percent(battery_mv());
    uint32_t t0 = now_ms(), t_bat = t0, ms;
    while ((ms = now_ms() - t0) < 1000) { draw(ms, true); bl_set(set.brightness); }
    request(set.start_last ? mode_to_id(set.last_mode) : ID_AUTO);
    save_pending = false;

    bool released = false, long_done = false, need_draw = true, prev_stale = true;
    int prev_busy = -1;
    uint32_t prev_sec = 0, t_last_draw = 0;
    uint32_t prev_fp = 0;
    for (;;) {
        poll();
        uint32_t t = now_ms();
        uint8_t down = ev_down, up = ev_up;
        ev_down = ev_up = 0;
        uint32_t held = keys_held(&k, t);
        if (down || up) need_draw = true;
        sys_feed();
        bool charging = rd(PA + INDR) >> 8 & 1;
        if (charging != (u.screen == SCR_CHARGE)) {
            ui_charging(&u, charging);
            if (charging) {
                uart_command(0x0C); // Şarjda ASIC NCV/Süreklilik buzzer'ı ötmesin (sessiz DC V)
                usb_disk_start();
            } else {
                usb_disk_stop();
                uart_command(wire_id(id)); // Eski ölçüm moduna dön
            }
            hold = false;
            need_draw = true;
        }
        if (u.screen == SCR_CHARGE) usb_disk_poll();
        bool got_pkt = packets();
        if (got_pkt) {
            // Adaptif yenileme: değer/mod/istatistik birebir aynıysa (boşta veya sabit ölçüm) ekranı hiç çizme
            uint32_t fp = (uint32_t)u.r.value ^ ((uint32_t)u.r.st << 24) ^ ((uint32_t)u.r.mode << 16)
                ^ ((uint32_t)u.r.unit << 8) ^ ((uint32_t)u.r.decimals << 4) ^ (uint32_t)(u.rel_on << 1)
                ^ ((uint32_t)u.ahold_st << 2) ^ (uint32_t)u.ahold_val.value
                ^ (uint32_t)u.min4 ^ (uint32_t)u.max4 ^ (uint32_t)(u.charge_uas >> 12) ^ (uint32_t)u.nhist;
            if (fp != prev_fp) {
                // Küçük LSB salınımında FPS'i yumuşat (~6.5 Hz), kritik değişimlerde anında çiz
                if (t - t_last_draw >= 150 || ui_short(&u, t) || ui_hv(&u, t) || u.r.st != RD_OK) {
                    prev_fp = fp;
                    need_draw = true;
                }
            }
        }

        if (!(k.down & K_POWER)) released = true; // açarken basılı tutulan tuş kapatmasın
        if (released && (k.down & K_POWER) && held >= 1000) { usb_disk_stop(); store_save(&u.set); power_off(); }
        if (down) long_done = false;
        if (u.screen == SCR_MENU || u.screen == SCR_INFO) {
            if (u.screen == SCR_INFO && (down & K_HOLD)) {
                // Bilgi (Fastfetch) ekranında HOLD: VOLT-DOOM: HIGH VOLTAGE!
                voltdoom_run(band_px, u.set.buzzer != 0);
                force_redraw = true;
                u.screen = SCR_MAIN;
                released = false;
                need_draw = true;
            } else if (u.screen == SCR_MENU && (u.sel == MI_GALLERY || u.sel == MI_GAMES) && (down & (K_V | K_A))) {
                uart_command(0x0C); // Sessiz DC V: galeri/oyun sırasında ASIC buzzer'ı ötmesin
                if (u.sel == MI_GALLERY) gallery_run(&u, band_px);
                else console_run(&u, band_px);
                while (keys_raw()) sys_feed();
                k = (keys_t){0};
                uart_command(wire_id(id)); // Eski ölçüm moduna dön
                force_redraw = true;
                released = false;
                need_draw = true;
            } else if (down && !(down & K_POWER) && ui_key(&u, menu_key(down))) {
                bl_set(u.set.brightness);
                store_save(&u.set);
                save_pending = false;
            }
            if (down & K_AUTO) long_done = true; // menüden çıkaran basış AUTO sayılmasın
        } else if (u.screen != SCR_CHARGE) {
            if (down & K_V) request(next_of(v_ids, sizeof v_ids));
            if (down & K_A) request(next_of(a_ids, sizeof a_ids));
            if ((k.down & K_NCV) && held >= 600 && !long_done) {
                long_done = true;
                beep_set(false);
                bool ok = w25q_save_screenshot(&u, t, band_px);
                ss_border_flash(ok ? 0xFFFFu : 0xF800u);
                if (ok) { pattern = BEEP_SHORT; t_beep = now_ms(); }
                for (uint32_t ft = now_ms(); now_ms() - ft < 220u; ) { poll(); sys_feed(); }
                force_redraw = true;
                need_draw = true;
            }
            if ((up & K_NCV) && !long_done) request(next_of(n_ids, sizeof n_ids));
            if ((k.down & K_HOLD) && held >= 500 && !long_done) { long_done = true; ui_rel_toggle(&u, t); need_draw = true; }
            if ((up & K_HOLD) && !long_done) {
                // Kısa basma döngüsü: Kapalı -> Manuel HOLD -> Oto-Tut (Auto-HOLD) -> Kapalı
                if (!hold && !u.ahold_st && have_last) { hold = true; }
                else if (hold) { hold = false; ui_ahold_set(&u, true); }
                else { hold = false; ui_ahold_set(&u, false); }
                need_draw = true;
            }
            if ((k.down & K_AUTO) && held >= 600 && !long_done) { long_done = true; ui_key(&u, KEY_OK); need_draw = true; }
            if ((up & K_AUTO) && !long_done) request(ID_AUTO);
        }
        if (save_pending && t - t_save >= 2000) { store_save(&u.set); save_pending = false; }

        bool stale = !u.have || t - u.t_rd >= UI_STALE_MS;
        if (stale != prev_stale) { prev_stale = stale; need_draw = true; }
        int busy = ui_busy(&u, t);
        if (busy != prev_busy) { prev_busy = busy; need_draw = true; }
        if (u.screen == SCR_INFO && t / 1000 != prev_sec) { prev_sec = t / 1000; need_draw = true; }

        bool fresh = u.have && u.r.st == RD_OK && t - u.t_rd < UI_STALE_MS;
        live = fresh && (u.r.mode == MD_LIVE || u.r.mode == MD_NCV) && u.r.value > 0;
        bool sh = ui_short(&u, t);

        int32_t lim = u.r.unit == UN_MV ? 30000 : 30;
        for (int i = 0; i < u.r.decimals; i++) lim *= 10;
        bool volt = fresh && (u.r.unit == UN_V || u.r.unit == UN_MV) && (u.r.value > lim || u.r.value < -lim);
        power_in_t in = {.key = down, .alert = live || sh || volt, .charging = charging, .valid = fresh, .mode = u.r.mode, .value = u.r.value, .dim_s = 60, .off_min = u.set.off_min};
        power_level_t lv = power_step(&pw, &in, t);
        if (lv == PW_OFF) { store_save(&u.set); power_off(); }
        bl_set(lv == PW_DIM ? 10 : u.set.brightness);
        if (t - t_bat >= 5000) {
            t_bat = t;
            uint8_t bat = battery_percent(battery_mv());
            if (bat != u.battery) { u.battery = bat; need_draw = true; }
        }
        if (need_draw) { need_draw = false; t_last_draw = t; draw(0, false); }
        link_cmd_t lc;
        if (u.screen != SCR_CHARGE && link_poll(&u, t, band_px, &lc)) {
            if (lc.key == 1 && (lc.val == ID_AUTO || lc.val == ID_CONT || (lc.val >= 0x09 && lc.val <= 0x16))) {
                request(lc.val);
            } else if (lc.key == 2 && lc.val < THEME_N) {
                u.set.theme = lc.val; store_save(&u.set); force_redraw = true;
            } else if (lc.key == 3) {
                uint8_t b = (uint8_t)((lc.val / 10u) * 10u);
                if (b < 10) b = 10;
                if (b > 100) b = 100;
                u.set.brightness = b; bl_set(b); store_save(&u.set);
            } else if (lc.key == 4) {
                u.set.buzzer = lc.val ? 1 : 0; store_save(&u.set);
            } else if (lc.key == 5) {
                u.set.wifi_en = lc.val ? 1 : 0; store_save(&u.set);
            } else if (lc.key == 6) {
                if (lc.val == 1) { if (have_last) { hold = !hold; if (hold) ui_ahold_set(&u, false); } }
                else if (lc.val == 2) ui_rel_toggle(&u, t);
                else if (lc.val == 3) { hold = false; ui_ahold_set(&u, u.ahold_st == 0); }
            } else if (lc.key == 7 && lc.val < 2) {
                u.set.lang = lc.val; store_save(&u.set); force_redraw = true;
            } else if (lc.key == 8 && lc.val < 2) {
                u.set.font = lc.val; store_save(&u.set); force_redraw = true;
            } else if (lc.key == 9 && (lc.val == 0 || lc.val == 5 || lc.val == 15 || lc.val == 30)) {
                u.set.off_min = lc.val; store_save(&u.set);
            } else if (lc.key == 10) {
                u.set.start_last = lc.val ? 1 : 0; store_save(&u.set);
            } else if (lc.key == 11 && lc.val < 3) {
                u.set.splash = lc.val; store_save(&u.set);
            } else if (lc.key == 12 && lc.val < 3) {
                u.set.view = lc.val; store_save(&u.set); force_redraw = true;
            } else if (lc.key == 13) {
                u.set.ble_en = lc.val ? 1 : 0; store_save(&u.set);
            } else if (lc.key == 14 && lc.val >= 1 && lc.val <= 5) {
                u.set.ahold_s = lc.val; store_save(&u.set);
            }
            need_draw = true;
        }
    }
}
