// SPDX-License-Identifier: GPL-3.0-or-later
// VOLT-DOOM: HIGH VOLTAGE (DMT-99 320x240 Band-Rendered Edition)
// Prosedürel 3D Raycaster + Prosedürel Doku + 1-Bit Chiptune Synth (<2.5 KB RAM)

#include "voltdoom.h"
#include "../hw/hw.h"
#include "../hw/link.h"
#include "../hw/sys.h"
#include <stdbool.h>
#include <stdint.h>

#define VD_W     320
#define VD_H     240
#define VD_RAYS  160   // 160 sütun -> 2x yatay ölçekle tam 320px genişlik
#define VD_HUD_Y 218

// DMT-99 tuş bitleri (hw/main.c ile birebir: PC8..PC12, PC2)
#define K_AUTO  1u
#define K_V     2u
#define K_NCV   4u
#define K_HOLD  8u
#define K_A     16u
#define K_POWER 32u

#define FP_SHIFT 16
#define FP_ONE   (1 << FP_SHIFT)
#define FP_MUL(a, b) ((int32_t)(((int64_t)(a) * (b)) >> FP_SHIFT))
#define FP_DIV(a, b) ((int32_t)(((int64_t)(a) << FP_SHIFT) / (b)))

#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8u) << 8) | (((g) & 0xFCu) << 3) | ((b) >> 3)))

static int32_t sin_lut[256];

static void init_math_lut(void) {
    // 5. derece Taylor (x - x^3/6 + x^5/120) ile 16.16 hassas çeyrek dalga sinüs tablosu
    for (int i = 0; i <= 64; i++) {
        // x = i * (pi / 128) in 16.16 fixed point (pi/128 * 65536 = 1608.495 -> 16085 / 10)
        int64_t x = ((int64_t)i * 16085LL + 5LL) / 10LL;
        int64_t x2 = (x * x) >> 16;
        int64_t x3 = (x2 * x) >> 16;
        int64_t x5 = (x3 * x2) >> 16;
        int32_t v = (int32_t)(x - (x3 / 6LL) + (x5 / 120LL));
        if (v > FP_ONE) v = FP_ONE;
        sin_lut[i] = v;
        if (i < 64) sin_lut[128 - i] = v;
    }
    for (int i = 1; i < 128; i++) sin_lut[128 + i] = -sin_lut[i];
    sin_lut[128] = 0;
}

static inline int32_t fp_sin(uint8_t a) { return sin_lut[a]; }
static inline int32_t fp_cos(uint8_t a) { return sin_lut[(uint8_t)(a + 64u)]; }

// E1M1 tarzı endüstriyel chiptune riff (piezo buzzer için 1 oktav yukarıda net duyulur)
static const uint16_t bass_riff[32] = {
    165, 165, 330, 165, 165, 294, 165, 165,
    262, 165, 165, 233, 165, 165, 247, 262,
    165, 165, 330, 165, 165, 294, 165, 165,
    262, 165, 165, 233, 233, 233, 0,   0
};

#define MAP_SIZE 16
static const uint8_t world_map[MAP_SIZE][MAP_SIZE] = {
    {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
    {1,0,0,0,0,0,2,0,0,0,0,0,0,0,0,1},
    {1,0,2,2,0,0,2,0,3,3,0,2,2,2,0,1},
    {1,0,2,0,0,0,0,0,0,0,0,0,0,2,0,1},
    {1,0,0,0,3,0,0,0,0,3,0,0,0,0,0,1},
    {1,2,0,0,3,0,1,1,1,3,0,0,2,0,0,1},
    {1,0,0,0,0,0,1,0,0,0,0,0,2,0,0,1},
    {1,0,3,3,0,0,0,0,0,0,2,0,0,0,0,1},
    {1,0,0,0,0,0,0,0,2,2,2,0,3,3,0,1},
    {1,0,2,0,0,1,1,0,0,0,0,0,0,0,0,1},
    {1,0,2,0,0,1,0,0,0,3,0,0,2,0,0,1},
    {1,0,0,0,0,0,0,0,0,3,0,0,2,0,0,1},
    {1,0,3,0,2,2,0,0,0,0,0,0,0,0,4,1},
    {1,0,3,0,0,0,0,2,0,0,3,3,0,0,4,1},
    {1,0,0,0,0,0,0,2,0,0,0,0,0,0,0,1},
    {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}
};

typedef struct {
    int32_t x, y;
    int16_t hp;
    uint8_t active, type;
} vd_enemy_t;

#define MAX_ENEMIES 6
static const vd_enemy_t init_enemies[MAX_ENEMIES] = {
    { 4 * FP_ONE + 32768,  2 * FP_ONE + 32768, 30, 1, 0 },
    { 8 * FP_ONE + 32768,  4 * FP_ONE + 32768, 50, 1, 1 },
    {12 * FP_ONE + 32768,  3 * FP_ONE + 32768, 30, 1, 0 },
    { 7 * FP_ONE + 32768,  9 * FP_ONE + 32768, 50, 1, 1 },
    {11 * FP_ONE + 32768, 11 * FP_ONE + 32768, 30, 1, 0 },
    {13 * FP_ONE + 32768, 13 * FP_ONE + 32768, 80, 1, 1 }
};

typedef struct {
    int32_t perp_dist;
    int32_t step_v;
    int16_t draw_start, draw_end, line_h;
    uint8_t wall, tex_u, side;
} ray_col_t;

typedef struct {
    int16_t sx0, sx1, sy0, sy1, h;
    int32_t dist;
    uint8_t type, valid;
} spr_proj_t;

static inline uint16_t wall_texel(uint8_t wtype, uint8_t u, uint8_t v, bool dark) {
    uint16_t col;
    if (wtype == 1) {
        if (v > 48 || v < 8) {
            col = ((u + v) & 16) ? RGB565(255, 200, 0) : RGB565(20, 20, 25);
        } else {
            uint8_t n = (uint8_t)(((u * 13 ^ v * 29) & 0x1F) + 70);
            col = RGB565(n, n, n + 10);
        }
    } else if (wtype == 2) {
        bool tr = ((u == 16 || u == 48) && (v & 7)) || (v == 32 && u > 16 && u < 48);
        int du = (int)u - 16, dv = (int)v - 32;
        col = (tr || du * du + dv * dv < 12) ? RGB565(240, 190, 40) : RGB565(10, 65, 30);
    } else if (wtype == 3) {
        col = (!(u & 7) || !(v & 7)) ? RGB565(180, 190, 200) : RGB565(30, 35, 55);
    } else {
        col = ((u ^ v) & 8) ? RGB565(0, 220, 255) : RGB565(255, 255, 255);
    }
    return dark ? (uint16_t)((col >> 1) & 0x7BEFu) : col;
}

void voltdoom_run(uint16_t *band_px, bool sound_on) {
    init_math_lut();
    vd_enemy_t en[MAX_ENEMIES];
    ray_col_t rays[VD_RAYS];
    spr_proj_t spr[MAX_ENEMIES];

    int32_t px = 1 * FP_ONE + 32768, py = 1 * FP_ONE + 32768;
    uint8_t pang = 0;
    int16_t hp = 100;
    uint16_t score = 0;
    uint8_t fire_anim = 0, dmg_flash = 0;
    bool won = false, fire_lock = false;

    uint32_t sfx_timer = 0, music_tick = 0;
    uint8_t sfx_type = 0, music_step = 0;
    for (int i = 0; i < MAX_ENEMIES; i++) en[i] = init_enemies[i];

    // Giriş tuşunun bırakılmasını bekle ve sesi temiz başlat
    beep_freq(0);
    while (keys_raw() & (K_POWER | K_HOLD | K_AUTO)) { sys_feed(); }

    link_reset_pad();
    uint32_t last_ms = now_ms(), frame = 0;
    for (;;) {
        sys_feed();
        uint8_t raw = keys_raw();
        if (raw & K_POWER) break; // POWER: multimetreye temiz dönüş

        uint32_t now = now_ms();
        uint32_t dt = now - last_ms;
        if (dt < 28u) { link_poll_pad(); continue; }
        last_ms = now;

        // Kablosuz BLE/LAN Gamepad (Android sanal/fiziksel kol) birleştirme
        uint8_t rpad = link_poll_pad();
        if (rpad & (1u << 4)) raw |= K_HOLD;
        if (rpad & (1u << 5)) raw |= K_NCV;
        if (rpad & (1u << 6)) raw |= K_A;
        if (rpad & (1u << 7)) raw |= K_V;
        if (rpad & ((1u << 0) | (1u << 1) | (1u << 3))) raw |= K_AUTO;

        // 1. Ses motoru (1-bit PWM synth)
        if (sound_on) {
            if (sfx_timer > 0) {
                if (sfx_timer <= dt) { sfx_timer = 0; sfx_type = 0; }
                else {
                    sfx_timer -= dt;
                    if (sfx_type == 1) beep_freq(900u + ((sfx_timer * 37u) & 0x7FFu));
                    else if (sfx_type == 2) beep_freq((sfx_timer & 8u) ? 90u : 150u);
                    else if (sfx_type == 3) beep_freq(180u + sfx_timer * 3u);
                }
            } else if (hp > 0 && !won) {
                music_tick += dt;
                if (music_tick >= 105u) {
                    music_tick -= 105u;
                    beep_freq(bass_riff[music_step++ & 31u]);
                } else if (music_tick > 85u) {
                    beep_freq(0);
                }
            } else {
                beep_freq(0);
            }
        }

        // 2. Bitiş / Yeniden başlatma ekranı
        if (hp <= 0 || won) {
            uint16_t ec = won ? RGB565(0, 180, 255) : RGB565(200, 15, 15);
            for (int y = 0; y < VD_H; y += BAND_H) {
                for (int i = 0; i < VD_W * BAND_H; i++) band_px[i] = ec;
                band_t b = {band_px, y, BAND_H};
                lcd_band(&b);
            }
            if (raw & K_AUTO) {
                px = 1 * FP_ONE + 32768; py = 1 * FP_ONE + 32768;
                pang = 0; hp = 100; score = 0; won = false; fire_anim = 0; dmg_flash = 0;
                for (int i = 0; i < MAX_ENEMIES; i++) en[i] = init_enemies[i];
                while (keys_raw() & K_AUTO) sys_feed();
            }
            continue;
        }

        // 3. Oyun fiziği (5 tuş: HOLD=ileri, NCV=geri, mA=sol, V=sağ, AUTO=ateş)
        int32_t dx = FP_MUL(fp_cos(pang), 5200);
        int32_t dy = FP_MUL(fp_sin(pang), 5200);
        if (raw & K_A) pang -= 4;
        if (raw & K_V) pang += 4;
        int32_t nx = px, ny = py;
        if (raw & K_HOLD) { nx += dx; ny += dy; }
        if (raw & K_NCV)  { nx -= dx; ny -= dy; }
        uint8_t cx = world_map[py >> FP_SHIFT][nx >> FP_SHIFT];
        if (cx == 0) px = nx;
        uint8_t cy = world_map[ny >> FP_SHIFT][px >> FP_SHIFT];
        if (cy == 0) py = ny;
        if (cx == 4 || cy == 4) { won = true; sfx_type = 1; sfx_timer = 350; }

        if ((raw & K_AUTO) && !fire_lock && fire_anim == 0) {
            fire_lock = true;
            fire_anim = 4;
            sfx_type = 1; sfx_timer = 110;
            int32_t dir_x = fp_cos(pang), dir_y = fp_sin(pang);
            for (int i = 0; i < MAX_ENEMIES; i++) {
                if (!en[i].active) continue;
                int32_t vx = en[i].x - px, vy = en[i].y - py;
                int32_t fwd = FP_MUL(vx, dir_x) + FP_MUL(vy, dir_y);
                int32_t lat = FP_MUL(vx, -dir_y) + FP_MUL(vy, dir_x);
                if (fwd > 0 && fwd < 5 * FP_ONE && lat > -24000 && lat < 24000) {
                    en[i].hp -= 20;
                    if (en[i].hp <= 0) {
                        en[i].active = 0;
                        score += 20;
                        sfx_type = 3; sfx_timer = 180;
                    }
                    break;
                }
            }
        } else if (!(raw & K_AUTO)) {
            fire_lock = false;
        }

        if (dmg_flash > 0) dmg_flash--;
        for (int i = 0; i < MAX_ENEMIES; i++) {
            if (!en[i].active) continue;
            int32_t vx = px - en[i].x, vy = py - en[i].y;
            int32_t vx8 = vx >> 8, vy8 = vy >> 8;
            int32_t dist2 = vx8 * vx8 + vy8 * vy8; // (1.0 birim)^2 = 256^2 = 65536
            if (dist2 < 36 * 65536 && dist2 > 16384) { // 0.5..6.0 birim gerçek Öklid menzili
                int32_t sx = en[i].x + (vx > 0 ? 1200 : -1200);
                if (world_map[en[i].y >> FP_SHIFT][sx >> FP_SHIFT] == 0) en[i].x = sx;
                int32_t sy = en[i].y + (vy > 0 ? 1200 : -1200);
                if (world_map[sy >> FP_SHIFT][en[i].x >> FP_SHIFT] == 0) en[i].y = sy;
            } else if (dist2 <= 16384) {
                if ((frame & 3u) == 0) {
                    hp -= 4;
                    dmg_flash = 4;
                    sfx_type = 2; sfx_timer = 60;
                }
            }
        }

        // 4. 160 sütun DDA raycast (kare başına 1 kez hesaplanır)
        int32_t dir_x = fp_cos(pang), dir_y = fp_sin(pang);
        int32_t plane_x = -FP_MUL(dir_y, 43253), plane_y = FP_MUL(dir_x, 43253);

        for (int r = 0; r < VD_RAYS; r++) {
            int32_t cam_x = ((2 * r * FP_ONE) / VD_RAYS) - FP_ONE;
            int32_t rdx = dir_x + FP_MUL(plane_x, cam_x);
            int32_t rdy = dir_y + FP_MUL(plane_y, cam_x);
            int mx = px >> FP_SHIFT, my = py >> FP_SHIFT;
            int32_t ddx = rdx == 0 ? 0x7FFFFFFF : (int32_t)(((int64_t)FP_ONE << FP_SHIFT) / (rdx < 0 ? -rdx : rdx));
            int32_t ddy = rdy == 0 ? 0x7FFFFFFF : (int32_t)(((int64_t)FP_ONE << FP_SHIFT) / (rdy < 0 ? -rdy : rdy));
            int stx, sty;
            int32_t sdx, sdy;
            if (rdx < 0) { stx = -1; sdx = FP_MUL(px - (mx << FP_SHIFT), ddx); }
            else         { stx =  1; sdx = FP_MUL(((mx + 1) << FP_SHIFT) - px, ddx); }
            if (rdy < 0) { sty = -1; sdy = FP_MUL(py - (my << FP_SHIFT), ddy); }
            else         { sty =  1; sdy = FP_MUL(((my + 1) << FP_SHIFT) - py, ddy); }
            uint8_t hit = 0, side = 0;
            while (!hit) {
                if (sdx < sdy) { sdx += ddx; mx += stx; side = 0; }
                else           { sdy += ddy; my += sty; side = 1; }
                hit = (mx < 0 || mx >= MAP_SIZE || my < 0 || my >= MAP_SIZE) ? 1 : world_map[my][mx];
            }
            int32_t pd = side == 0 ? (sdx - ddx) : (sdy - ddy);
            if (pd < 1024) pd = 1024;
            int lh = (int)((VD_H * FP_ONE) / pd);
            int ds = -lh / 2 + VD_H / 2, de = lh / 2 + VD_H / 2;
            if (ds < 0) ds = 0;
            if (de >= VD_HUD_Y) de = VD_HUD_Y - 1;
            int32_t wx = side == 0 ? (py + FP_MUL(pd, rdy)) : (px + FP_MUL(pd, rdx));
            rays[r].perp_dist = pd;
            rays[r].draw_start = (int16_t)ds;
            rays[r].draw_end = (int16_t)de;
            rays[r].line_h = (int16_t)(lh > 0 ? lh : 1);
            rays[r].step_v = (64 << 16) / rays[r].line_h;
            rays[r].wall = hit;
            rays[r].tex_u = (uint8_t)((wx >> 10) & 63);
            rays[r].side = side;
        }

        // Düşman projeksiyonları
        int32_t det = FP_MUL(plane_x, dir_y) - FP_MUL(dir_x, plane_y);
        int32_t inv_det = det ? FP_DIV(FP_ONE, det) : FP_ONE;
        for (int i = 0; i < MAX_ENEMIES; i++) {
            spr[i].valid = 0;
            if (!en[i].active) continue;
            int32_t sx = en[i].x - px, sy = en[i].y - py;
            int32_t tx = FP_MUL(inv_det, FP_MUL(dir_y, sx) - FP_MUL(dir_x, sy));
            int32_t ty = FP_MUL(inv_det, -FP_MUL(plane_y, sx) + FP_MUL(plane_x, sy));
            if (ty <= 4096) continue;
            int scx = (int)(((VD_W / 2) * (int64_t)(FP_ONE + FP_DIV(tx, ty))) >> FP_SHIFT);
            int sh = (int)((VD_H * FP_ONE) / ty);
            if (sh <= 0) continue;
            spr[i].sx0 = (int16_t)(scx - sh / 2);
            spr[i].sx1 = (int16_t)(scx + sh / 2);
            spr[i].sy0 = (int16_t)(VD_H / 2 - sh / 2);
            spr[i].sy1 = (int16_t)(VD_H / 2 + sh / 2);
            spr[i].h = (int16_t)sh;
            spr[i].dist = ty;
            spr[i].type = en[i].type;
            spr[i].valid = 1;
        }

        int bob_x = (fp_cos((uint8_t)(frame * 8u)) >> 14);
        int bob_y = (fp_sin((uint8_t)(frame * 16u)) >> 14);
        int gun_cx = VD_W / 2 + bob_x;
        int gun_top = VD_HUD_Y - 50 + (bob_y < 0 ? -bob_y : bob_y);

        // 5. 10 yatay bantta 320x240 doğrudan LCD'ye akıt (0 B ek framebuffer!)
        for (int by = 0; by < VD_H; by += BAND_H) {
            for (int ry = 0; ry < BAND_H; ry++) {
                int y = by + ry;
                uint16_t *row = band_px + ry * VD_W;
                if (y >= VD_HUD_Y) {
                    // Multimetre HUD barı (alt 22 px)
                    uint16_t bg = (y == VD_HUD_Y) ? RGB565(255, 200, 0) : RGB565(15, 18, 22);
                    for (int x = 0; x < VD_W; x++) row[x] = bg;
                    if (y >= VD_H - 16 && y < VD_H - 6) {
                        int hw = hp > 0 ? hp : 0;
                        uint16_t hc = hp > 40 ? RGB565(0, 230, 90) : RGB565(255, 40, 40);
                        for (int x = 10; x < 10 + hw; x++) row[x] = hc;
                        int sw = score > 120 ? 120 : score;
                        for (int x = VD_W - 130; x < VD_W - 130 + sw; x++) row[x] = RGB565(0, 200, 255);
                    }
                    continue;
                }
                // Tavan / Zemin gradyanı
                uint16_t bg;
                if (y < VD_H / 2) {
                    uint8_t sh = (uint8_t)((VD_H / 2 - y) >> 2);
                    bg = dmg_flash ? RGB565(160, 20, 20) : RGB565(sh >> 1, sh >> 1, sh + 15);
                } else {
                    uint8_t sh = (uint8_t)((y - VD_H / 2) >> 1);
                    bg = RGB565(sh >> 1, sh >> 1, sh >> 1);
                }
                // Duvarlar (160 ray -> 2 piksel genişlik)
                for (int r = 0; r < VD_RAYS; r++) {
                    uint16_t c = bg;
                    if (y >= rays[r].draw_start && y <= rays[r].draw_end) {
                        int32_t tp = (y - VD_H / 2 + rays[r].line_h / 2) * rays[r].step_v;
                        c = wall_texel(rays[r].wall, rays[r].tex_u, (uint8_t)((tp >> 16) & 63), rays[r].side != 0);
                    }
                    row[r * 2] = c;
                    row[r * 2 + 1] = c;
                }
                // Düşman sprite'ları
                for (int i = 0; i < MAX_ENEMIES; i++) {
                    if (!spr[i].valid || y < spr[i].sy0 || y >= spr[i].sy1) continue;
                    int v = ((y - spr[i].sy0) * 32) / spr[i].h - 16;
                    int x0 = spr[i].sx0 < 0 ? 0 : spr[i].sx0;
                    int x1 = spr[i].sx1 > VD_W ? VD_W : spr[i].sx1;
                    for (int x = x0; x < x1; x++) {
                        if (spr[i].dist >= rays[x >> 1].perp_dist) continue;
                        int u = ((x - spr[i].sx0) * 32) / spr[i].h - 16;
                        if (spr[i].type == 0) {
                            int d2 = u * u + v * v;
                            int spk = ((u * 7 ^ v * 11 ^ (int)frame) & 15);
                            if (d2 < 64 + spk * 4)
                                row[x] = (d2 < 25) ? RGB565(255, 255, 255) : RGB565(40, 160, 255);
                        } else if (u > -9 && u < 9 && v > -12 && v < 14) {
                            row[x] = (v < -7) ? RGB565(220, 40, 40) : (u > 3) ? RGB565(200, 200, 210) : RGB565(25, 30, 40);
                        }
                    }
                }
                // Nişangah (+)
                if (y == VD_H / 2) {
                    for (int x = VD_W / 2 - 5; x <= VD_W / 2 + 5; x++) row[x] = RGB565(0, 255, 180);
                } else if (y >= VD_H / 2 - 5 && y <= VD_H / 2 + 5) {
                    row[VD_W / 2] = RGB565(0, 255, 180);
                }
                // Tesla Bobini silahı + Toroid
                if (y >= gun_top && y < VD_HUD_Y) {
                    int hw = 14 + ((y - gun_top) >> 2);
                    uint16_t cc = (y & 3) ? RGB565(210, 110, 30) : RGB565(60, 30, 10);
                    int x0 = gun_cx - hw; if (x0 < 0) x0 = 0;
                    int x1 = gun_cx + hw; if (x1 >= VD_W) x1 = VD_W - 1;
                    for (int x = x0; x <= x1; x++) row[x] = cc;
                }
                if (y >= gun_top - 8 && y <= gun_top + 8) {
                    int dy = y - gun_top;
                    for (int dx = -18; dx <= 18; dx++) {
                        if (dx * dx + dy * dy * 4 < 280) {
                            int px2 = gun_cx + dx;
                            if (px2 >= 0 && px2 < VD_W) row[px2] = RGB565(180, 195, 210);
                        }
                    }
                }
                // Ateşleme anında Yüksek Gerilim Yıldırım Arkı
                if (fire_anim > 0 && y >= VD_H / 2 && y < gun_top) {
                    int prog = ((y - VD_H / 2) * 16) / (gun_top - VD_H / 2 + 1);
                    int ax = VD_W / 2 + ((gun_cx - VD_W / 2) * prog) / 16 + (((int)(frame * 31u + (uint32_t)y * 17u) & 15) - 8);
                    for (int w = -2; w <= 2; w++) {
                        int px2 = ax + w;
                        if (px2 >= 0 && px2 < VD_W)
                            row[px2] = (w == 0) ? RGB565(255, 255, 255) : RGB565(60, 200, 255);
                    }
                }
            }
            band_t b = {band_px, by, BAND_H};
            lcd_band(&b);
        }
        if (fire_anim > 0) fire_anim--;
        frame++;
    }
    beep_freq(0);
    while (keys_raw() & K_POWER) sys_feed();
}
