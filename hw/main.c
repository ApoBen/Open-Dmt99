// SPDX-License-Identifier: GPL-3.0-or-later
#include "../meter/cont.h"
#include "../meter/packet.h"
#include "../power/power.h"
#include "../ui/beep.h"
#include "adc.h"
#include "hw.h"
#include "io.h"
#include "sys.h"

enum { K_AUTO = 1, K_V = 2, K_NCV = 4, K_HOLD = 8, K_A = 16, K_POWER = 32 }; // keys_raw bitleri
enum { ID_AUTO = 0x14 };
static const uint8_t v_ids[] = {0x0C, 0x0D, 0x0B, 0x0A, 0x0F, 0x12}; // V=, V~, ohm, kapasite, Hz, sıcaklık
static const uint8_t a_ids[] = {0x11, 0x10, 0x16, 0x15};             // mA=, A=, mA~, A~
static const uint8_t n_ids[] = {0x09, 0x13};                         // NCV, canlı uç

static ui_t u;
static cont_t ct;
static reading_t last;
static bool have_last, hold, cont_on;
static uint8_t mode, id = ID_AUTO, tries;
static uint32_t t_cmd;
static struct { uint8_t n, b[13]; } q[8];
static uint8_t q_in, q_out;

static void request(uint8_t next) {
    id = next;
    tries = 3;
    t_cmd = now_ms();
    hold = have_last = u.have = false;
    uart_command(id);
}
static uint8_t next_of(const uint8_t *ids, int n) {
    for (int i = 0; i < n; i++) if (ids[i] == id) return ids[(i + 1) % n];
    return ids[0];
}
// Bantlar arasında da çağrılır: paket kaçmaz, kısa devre sesi ekranı beklemez.
static void poll(void) {
    uint8_t n = (uint8_t)uart_frame(q[q_in].b);
    uint32_t t = now_ms();
    if (n) {
        uint8_t m = mode;
        reading_t r;
        if (packet_read(q[q_in].b, n, &m, &r)) cont_on = cont_feed(&ct, &r, t);
        q[q_in].n = n;
        if ((q_in + 1) % 8 != q_out) q_in = (q_in + 1) % 8;
    } else cont_on = cont_tick(&ct, t);
    if (cont_on && u.set.buzzer && u.screen != SCR_CHARGE) beep_set(true);
}
static void packets(void) {
    for (; q_out != q_in; q_out = (q_out + 1) % 8) {
        const uint8_t *p = q[q_out].b;
        reading_t r;
        if (q[q_out].n == 10 && p[2] == 0xFD && p[3] == id) tries = 0; // çip modu onayladı
        if (!packet_read(p, q[q_out].n, &mode, &r) || tries || u.screen == SCR_CHARGE) continue;
        if (!hold) { last = r; have_last = true; }
        last.hold = hold;
        ui_feed(&u, &last, now_ms());
    }
    if (tries && now_ms() - t_cmd >= 400) { // onay gelmedi: yinele, sonunda çipin dediğini göster
        t_cmd = now_ms();
        if (--tries) uart_command(id);
    }
}
static void draw(uint32_t splash_ms, bool splash) {
    static uint16_t px[LCD_W * BAND_H];
    uint32_t t = now_ms();
    for (int y = 0; y < LCD_H; y += BAND_H) {
        band_t b = {px, y, BAND_H};
        if (splash) ui_splash(&u, &b, splash_ms); else ui_draw(&u, &b, t);
        lcd_band(&b);
        poll();
        sys_feed();
    }
}
static int menu_key(uint8_t k) {
    return k & K_V ? KEY_UP : k & K_A ? KEY_DOWN : k & K_HOLD ? KEY_LEFT : k & K_NCV ? KEY_RIGHT : k & K_AUTO ? KEY_OK : -1;
}

int main(void) {
    keys_t k = {0};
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
    settings_default(&set); // shortcut: ayarlar kalıcı değil, store.c gelince flash'tan okunacak
    ui_init(&u, &set);
    u.battery = battery_percent(battery_mv());
    uint32_t t0 = now_ms(), t_bat = t0, t_draw = 0, t_beep = 0, ms;
    while ((ms = now_ms() - t0) < 1000) { draw(ms, true); bl_set(set.brightness); }
    request(ID_AUTO);

    bool released = false, long_done = false, was_short = false;
    int pattern = BEEP_NONE;
    for (;;) {
        uint32_t t = now_ms();
        uint8_t before = k.down, down = keys_step(&k, keys_raw(), t), up = before & (uint8_t)~k.down;
        uint32_t held = keys_held(&k, t);
        bool dirty = down || up || q_in != q_out;
        sys_feed();
        poll();
        bool charging = rd(PA + INDR) >> 8 & 1;
        if (charging != (u.screen == SCR_CHARGE)) { ui_charging(&u, charging); hold = false; dirty = true; }
        packets();

        if (!(k.down & K_POWER)) released = true; // açarken basılı tutulan tuş kapatmasın
        if (released && (k.down & K_POWER) && held >= 1000) power_off();
        if (down) { pattern = BEEP_KEY; t_beep = t; long_done = false; }
        if (u.screen == SCR_MENU) {
            if (down && !(down & K_POWER) && ui_key(&u, menu_key(down))) bl_set(u.set.brightness);
            if (down & K_AUTO) long_done = true; // menüden çıkaran basış AUTO sayılmasın
        } else if (u.screen != SCR_CHARGE) {
            if (down & K_V) request(next_of(v_ids, sizeof v_ids));
            if (down & K_A) request(next_of(a_ids, sizeof a_ids));
            if (down & K_NCV) request(next_of(n_ids, sizeof n_ids));
            if ((down & K_HOLD) && have_last) hold = !hold;
            if ((k.down & K_AUTO) && held >= 600 && !long_done) { long_done = true; ui_key(&u, KEY_OK); dirty = true; }
            if ((up & K_AUTO) && !long_done) request(ID_AUTO);
            if ((up & K_POWER) && released && t > t0 + 1500) ui_key(&u, KEY_RIGHT); // grafik
        }

        bool fresh = u.have && u.r.st == RD_OK && t - u.t_rd < UI_STALE_MS;
        bool live = fresh && (u.r.mode == MD_LIVE || u.r.mode == MD_NCV) && u.r.value > 0;
        bool sh = ui_short(&u, t);
        if (sh && !was_short && !cont_on) { pattern = BEEP_SHORT; t_beep = t; }
        was_short = sh;
        beep_set(u.set.buzzer && u.screen != SCR_CHARGE && (cont_on || (live && t / 100 % 2) || beep_on(&u.set, pattern, t - t_beep)));

        int32_t lim = u.r.unit == UN_MV ? 30000 : 30;
        for (int i = 0; i < u.r.decimals; i++) lim *= 10;
        bool volt = fresh && (u.r.unit == UN_V || u.r.unit == UN_MV) && (u.r.value > lim || u.r.value < -lim);
        power_in_t in = {.key = down, .alert = live || sh || volt, .charging = charging, .valid = fresh, .mode = u.r.mode, .value = u.r.value, .dim_s = 60, .off_min = u.set.off_min};
        power_level_t lv = power_step(&pw, &in, t);
        if (lv == PW_OFF) power_off();
        bl_set(lv == PW_DIM ? 10 : u.set.brightness);
        if (t - t_bat >= 5000) { t_bat = t; u.battery = battery_percent(battery_mv()); dirty = true; }
        if (dirty || t - t_draw >= 250) { t_draw = t; draw(0, false); }
    }
}
