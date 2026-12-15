// SPDX-License-Identifier: GPL-3.0-or-later
#include "doom.h"
#include <stddef.h>

// 256-entry Q8.8 sine table: round(sin(i * 2*pi / 256) * 256)
static const int16_t doom_sin_tbl[256] = {
       0,    6,   13,   19,   25,   31,   38,   44,   50,   56,   62,   68,   74,   80,   86,   92,
      98,  104,  109,  115,  121,  126,  132,  137,  142,  147,  152,  157,  162,  167,  172,  177,
     181,  185,  190,  194,  198,  202,  206,  209,  213,  216,  220,  223,  226,  229,  231,  234,
     237,  239,  241,  243,  245,  247,  248,  250,  251,  252,  253,  254,  255,  255,  256,  256,
     256,  256,  256,  255,  255,  254,  253,  252,  251,  250,  248,  247,  245,  243,  241,  239,
     237,  234,  231,  229,  226,  223,  220,  216,  213,  209,  206,  202,  198,  194,  190,  185,
     181,  177,  172,  167,  162,  157,  152,  147,  142,  137,  132,  126,  121,  115,  109,  104,
      98,   92,   86,   80,   74,   68,   62,   56,   50,   44,   38,   31,   25,   19,   13,    6,
       0,   -6,  -13,  -19,  -25,  -31,  -38,  -44,  -50,  -56,  -62,  -68,  -74,  -80,  -86,  -92,
     -98, -104, -109, -115, -121, -126, -132, -137, -142, -147, -152, -157, -162, -167, -172, -177,
    -181, -185, -190, -194, -198, -202, -206, -209, -213, -216, -220, -223, -226, -229, -231, -234,
    -237, -239, -241, -243, -245, -247, -248, -250, -251, -252, -253, -254, -255, -255, -256, -256,
    -256, -256, -256, -255, -255, -254, -253, -252, -251, -250, -248, -247, -245, -243, -241, -239,
    -237, -234, -231, -229, -226, -223, -220, -216, -213, -209, -206, -202, -198, -194, -190, -185,
    -181, -177, -172, -167, -162, -157, -152, -147, -142, -137, -132, -126, -121, -115, -109, -104,
     -98,  -92,  -86,  -80,  -74,  -68,  -62,  -56,  -50,  -44,  -38,  -31,  -25,  -19,  -13,   -6
};

static inline int16_t doom_sin(uint8_t a) { return doom_sin_tbl[a]; }
static inline int16_t doom_cos(uint8_t a) { return doom_sin_tbl[(uint8_t)(a + 64u)]; }

// 16x16 dungeon map: 0=empty, 1=brick, 2=tech panel, 3=stone
static const uint8_t doom_map[DOOM_MAP_H][DOOM_MAP_W] = {
    {1,1,1,1,1,1,1,1,2,2,2,2,3,3,3,3},
    {1,0,0,0,0,0,0,0,0,0,0,2,0,0,0,3},
    {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3},
    {1,0,0,2,2,0,0,1,1,0,0,2,0,3,0,3},
    {1,0,0,2,0,0,0,0,1,0,0,0,0,3,0,3},
    {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3},
    {1,0,0,0,0,3,3,0,0,2,2,0,0,0,0,3},
    {1,0,1,0,0,3,0,0,0,0,2,0,0,1,0,3},
    {2,0,1,0,0,0,0,0,0,0,0,0,0,1,0,2},
    {2,0,0,0,0,0,0,1,1,0,0,0,0,0,0,2},
    {2,0,0,2,0,0,0,1,0,0,0,3,3,0,0,2},
    {2,0,0,2,0,0,0,0,0,0,0,3,0,0,0,2},
    {3,0,0,0,0,1,1,0,0,2,0,0,0,0,0,1},
    {3,0,3,0,0,0,0,0,0,2,0,0,0,1,0,1},
    {3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
    {3,3,3,3,2,2,2,2,1,1,1,1,1,1,1,1},
};

static inline uint8_t doom_tile(int mx, int my) {
    if (mx < 0 || my < 0 || mx >= DOOM_MAP_W || my >= DOOM_MAP_H) return 1;
    return doom_map[my][mx];
}

static inline uint16_t doom_rgb565(int r, int g, int b) {
    if (r < 0) r = 0;
    if (g < 0) g = 0;
    if (b < 0) b = 0;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// Shade an RGB565 color by factor (0..256)
static inline uint16_t doom_shade(uint16_t c, int f) {
    if (f >= 256) return c;
    if (f <= 0) return 0;
    int r = ((c >> 11) & 31) * f >> 8;
    int g = ((c >> 5) & 63) * f >> 8;
    int b = (c & 31) * f >> 8;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

static void doom_spawn_wave(doom_t *g) {
    // 8 enemies + 4 pickups (medkits & ammo)
    // Entity 0 is directly in front of player spawn (2.5, 2.5) facing East
    static const struct { uint8_t x, y, kind; } spawns[DOOM_MAX_ENT] = {
        { 5,  2, DOOM_ENT_IMP    },
        { 9,  2, DOOM_ENT_IMP    },
        { 6,  5, DOOM_ENT_DEMON  },
        {13,  5, DOOM_ENT_IMP    },
        { 3,  8, DOOM_ENT_DEMON  },
        {10,  8, DOOM_ENT_IMP    },
        { 6, 11, DOOM_ENT_DEMON  },
        {12, 13, DOOM_ENT_IMP    },
        { 4,  4, DOOM_ENT_MEDKIT },
        {12,  2, DOOM_ENT_AMMO   },
        { 2, 13, DOOM_ENT_MEDKIT },
        {11, 12, DOOM_ENT_AMMO   },
    };
    for (int i = 0; i < DOOM_MAX_ENT; i++) {
        g->ent[i].x = (int16_t)((spawns[i].x << 8) + 128);
        g->ent[i].y = (int16_t)((spawns[i].y << 8) + 128);
        g->ent[i].kind = spawns[i].kind;
        g->ent[i].hit_flash = 0;
        g->ent[i].ai_cd = (uint8_t)(20 + i * 5);
        if (spawns[i].kind == DOOM_ENT_IMP) {
            g->ent[i].hp = (uint8_t)(50 + g->wave * 10);
        } else if (spawns[i].kind == DOOM_ENT_DEMON) {
            g->ent[i].hp = (uint8_t)(75 + g->wave * 15);
        } else {
            g->ent[i].hp = 1; // pickup active
        }
    }
}

void doom_init(doom_t *g) {
    for (size_t i = 0; i < sizeof(*g); i++) ((uint8_t *)g)[i] = 0;
    g->px = (2 << 8) + 128; // 2.5
    g->py = (2 << 8) + 128; // 2.5
    g->angle = 0;           // facing East (+X)
    g->hp = 100;
    g->ammo = 32;
    g->wave = 0;
    doom_spawn_wave(g);
    doom_frame_prep(g);
}

static bool doom_can_stand(int16_t x, int16_t y) {
    const int16_t r = 64; // 0.25 tile collision radius
    if (doom_tile((x - r) >> 8, (y - r) >> 8)) return false;
    if (doom_tile((x + r) >> 8, (y - r) >> 8)) return false;
    if (doom_tile((x - r) >> 8, (y + r) >> 8)) return false;
    if (doom_tile((x + r) >> 8, (y + r) >> 8)) return false;
    return true;
}

void doom_frame_prep(doom_t *g) {
    int32_t dir_x = doom_cos(g->angle);
    int32_t dir_y = doom_sin(g->angle);
    // FOV plane (~66 deg -> 170/256)
    int32_t plane_x = -(dir_y * 170) >> 8;
    int32_t plane_y =  (dir_x * 170) >> 8;

    for (int x = 0; x < LCD_W; x++) {
        int32_t cam_x = ((2 * x - LCD_W) * 256) / LCD_W;
        int32_t ray_dx = dir_x + ((plane_x * cam_x) >> 8);
        int32_t ray_dy = dir_y + ((plane_y * cam_x) >> 8);

        int map_x = g->px >> 8;
        int map_y = g->py >> 8;

        int32_t adx = ray_dx < 0 ? -ray_dx : ray_dx;
        int32_t ady = ray_dy < 0 ? -ray_dy : ray_dy;
        int32_t delta_x = adx ? (65536 / adx) : 0x003FFFFF;
        int32_t delta_y = ady ? (65536 / ady) : 0x003FFFFF;

        int step_x, step_y;
        int32_t side_x, side_y;
        int32_t frac_x = g->px & 255;
        int32_t frac_y = g->py & 255;

        if (adx == 0) {
            step_x = 0;
            side_x = 0x3FFFFFFF;
        } else if (ray_dx < 0) {
            step_x = -1;
            side_x = (frac_x * delta_x) >> 8;
        } else {
            step_x = 1;
            side_x = ((256 - frac_x) * delta_x) >> 8;
        }
        if (ady == 0) {
            step_y = 0;
            side_y = 0x3FFFFFFF;
        } else if (ray_dy < 0) {
            step_y = -1;
            side_y = (frac_y * delta_y) >> 8;
        } else {
            step_y = 1;
            side_y = ((256 - frac_y) * delta_y) >> 8;
        }

        uint8_t tile = 1;
        int side = 0;
        for (int s = 0; s < 32; s++) {
            if (side_x < side_y) {
                side_x += delta_x;
                map_x += step_x;
                side = 0;
            } else {
                side_y += delta_y;
                map_y += step_y;
                side = 1;
            }
            tile = doom_tile(map_x, map_y);
            if (tile) break;
        }

        int32_t perp = (side == 0) ? (side_x - delta_x) : (side_y - delta_y);
        if (perp < 24) perp = 24;
        if (perp > 16384) perp = 16384;

        int32_t hit_coord = (side == 0)
            ? (g->py + ((perp * ray_dy) >> 8))
            : (g->px + ((perp * ray_dx) >> 8));

        g->zbuf[x] = (int16_t)perp;
        int32_t h = (DOOM_VIEW_H * 256) / perp;
        if (h > 1024) h = 1024;
        g->col_h[x] = (int16_t)h;
        g->col_u[x] = (uint8_t)((hit_coord >> 4) & 15);
        g->col_info[x] = (uint8_t)((tile & 0x0F) | (side ? 0x10 : 0));
    }

    // Project visible sprites
    g->spr_n = 0;
    g->aim_target = false;
    int32_t right_x = -dir_y;
    int32_t right_y =  dir_x;

    for (uint8_t i = 0; i < DOOM_MAX_ENT; i++) {
        const doom_ent_t *e = &g->ent[i];
        if (e->kind == DOOM_ENT_NONE || e->hp == 0) continue;
        int32_t dx = e->x - g->px;
        int32_t dy = e->y - g->py;
        int32_t tz = (dir_x * dx + dir_y * dy) >> 8;
        if (tz < 48 || tz > 4096) continue;
        int32_t lat = (right_x * dx + right_y * dy) >> 8;
        int32_t sx = (LCD_W / 2) + (lat * (LCD_W / 2) * 256) / (tz * 170);
        int32_t hh = (DOOM_VIEW_H * 112) / tz;
        if (hh < 4) hh = 4;
        if (hh > DOOM_VIEW_H) hh = DOOM_VIEW_H;
        if (sx + hh < 0 || sx - hh >= LCD_W) continue;

        doom_spr_t sp = { (int16_t)sx, (int16_t)tz, (int16_t)hh, i };
        // Insertion sort descending by dist (far to near)
        int pos = g->spr_n;
        while (pos > 0 && g->spr[pos - 1].dist < sp.dist) {
            g->spr[pos] = g->spr[pos - 1];
            pos--;
        }
        g->spr[pos] = sp;
        g->spr_n++;

        // Check if crosshair is aimed at live enemy
        if ((e->kind == DOOM_ENT_IMP || e->kind == DOOM_ENT_DEMON) &&
            tz < g->zbuf[LCD_W / 2]) {
            int32_t diff = sx - (LCD_W / 2);
            if (diff < 0) diff = -diff;
            if (diff <= (hh * 2) / 3 + 4) g->aim_target = true;
        }
    }
}

static void doom_fire(doom_t *g) {
    if (g->ammo == 0 || g->fire_cd > 0) return;
    g->ammo--;
    g->fire_cd = 220;
    g->recoil = 10;
    g->flash = 3;
    g->beep_ms = 35;

    // Hitscan check against closest live enemy in crosshair cone
    int best_idx = -1;
    int16_t best_dist = g->zbuf[LCD_W / 2];
    for (int i = 0; i < g->spr_n; i++) {
        const doom_spr_t *sp = &g->spr[i];
        const doom_ent_t *e = &g->ent[sp->ent_idx];
        if (e->kind != DOOM_ENT_IMP && e->kind != DOOM_ENT_DEMON) continue;
        if (e->hp == 0 || sp->dist >= best_dist) continue;
        int32_t diff = sp->sx - (LCD_W / 2);
        if (diff < 0) diff = -diff;
        if (diff <= (sp->half_h * 2) / 3 + 8) {
            best_dist = sp->dist;
            best_idx = sp->ent_idx;
        }
    }

    if (best_idx >= 0) {
        doom_ent_t *e = &g->ent[best_idx];
        e->hit_flash = 4;
        if (e->hp <= 25) {
            e->hp = 0;
            g->kills++;
            g->score += (e->kind == DOOM_ENT_DEMON) ? 150 : 100;
            g->beep_ms = 70;
        } else {
            e->hp -= 25;
            g->score += 10;
        }
    }
}

void doom_step(doom_t *g, uint8_t keys, uint32_t dt_ms) {
    if (dt_ms > 100) dt_ms = 100;
    if (g->beep_ms > dt_ms) g->beep_ms -= (uint16_t)dt_ms;
    else g->beep_ms = 0;

    if (g->game_over) {
        if ((keys & DOOM_K_AUTO) && !(g->prev_keys & DOOM_K_AUTO)) {
            doom_init(g);
        }
        g->prev_keys = keys;
        return;
    }

    if (g->fire_cd > dt_ms) g->fire_cd -= (uint16_t)dt_ms;
    else g->fire_cd = 0;
    if (g->recoil > 0) g->recoil--;
    if (g->flash > 0) g->flash--;
    if (g->hurt_flash > 0) g->hurt_flash--;

    // Turn left / right (~140 deg/s => ~100 angle units/s)
    int32_t turn = (int32_t)(dt_ms * 100) / 1000;
    if (turn < 1 && dt_ms > 0) turn = 1;
    if (keys & DOOM_K_A) g->angle = (uint8_t)(g->angle - turn);
    if (keys & DOOM_K_V) g->angle = (uint8_t)(g->angle + turn);

    // Move forward / backward (~2.8 tiles/s => ~720 Q8.8 units/s)
    int32_t move = 0;
    if (keys & DOOM_K_HOLD) move += (int32_t)(dt_ms * 720) / 1000;
    if (keys & DOOM_K_NCV)  move -= (int32_t)(dt_ms * 560) / 1000;

    if (move != 0) {
        int16_t dx = (int16_t)((doom_cos(g->angle) * move) >> 8);
        int16_t dy = (int16_t)((doom_sin(g->angle) * move) >> 8);
        if (doom_can_stand((int16_t)(g->px + dx), g->py)) g->px = (int16_t)(g->px + dx);
        if (doom_can_stand(g->px, (int16_t)(g->py + dy))) g->py = (int16_t)(g->py + dy);
        g->bob_phase = (uint8_t)(g->bob_phase + 14);
    }

    // Fire weapon
    if (keys & DOOM_K_AUTO) {
        doom_fire(g);
    }
    g->prev_keys = keys;

    // Entity updates (pickups + simple enemy AI)
    int live_enemies = 0;
    for (int i = 0; i < DOOM_MAX_ENT; i++) {
        doom_ent_t *e = &g->ent[i];
        if (e->kind == DOOM_ENT_NONE || e->hp == 0) continue;
        if (e->hit_flash > 0) e->hit_flash--;

        int32_t dx = g->px - e->x;
        int32_t dy = g->py - e->y;
        int32_t adx = dx < 0 ? -dx : dx;
        int32_t ady = dy < 0 ? -dy : dy;
        int32_t manhattan = adx + ady;

        if (e->kind == DOOM_ENT_MEDKIT || e->kind == DOOM_ENT_AMMO) {
            if (manhattan < 180) {
                if (e->kind == DOOM_ENT_MEDKIT && g->hp < 100) {
                    g->hp = (uint8_t)(g->hp + 25 > 100 ? 100 : g->hp + 25);
                    e->hp = 0;
                    g->beep_ms = 25;
                } else if (e->kind == DOOM_ENT_AMMO && g->ammo < 99) {
                    g->ammo = (uint8_t)(g->ammo + 12 > 99 ? 99 : g->ammo + 12);
                    e->hp = 0;
                    g->beep_ms = 25;
                }
            }
            continue;
        }

        live_enemies++;
        // Enemy slowly stalks player when within 5 tiles
        if (manhattan > 180 && manhattan < 1280) {
            int32_t step = (int32_t)(dt_ms * 160) / 1000;
            if (step < 1 && dt_ms > 0) step = 1;
            int16_t nx = (int16_t)(e->x + (dx > 0 ? step : (dx < 0 ? -step : 0)));
            int16_t ny = (int16_t)(e->y + (dy > 0 ? step : (dy < 0 ? -step : 0)));
            if (doom_can_stand(nx, e->y)) e->x = nx;
            if (doom_can_stand(e->x, ny)) e->y = ny;
        } else if (manhattan <= 180) {
            if (e->ai_cd > 0) {
                e->ai_cd--;
            } else {
                e->ai_cd = 30;
                uint8_t dmg = (e->kind == DOOM_ENT_DEMON) ? 10 : 6;
                g->hurt_flash = 5;
                g->beep_ms = 50;
                if (g->hp <= dmg) {
                    g->hp = 0;
                    g->game_over = true;
                } else {
                    g->hp -= dmg;
                }
            }
        }
    }

    if (live_enemies == 0) {
        g->wave++;
        g->score += 500;
        g->ammo = (uint8_t)(g->ammo + 16 > 99 ? 99 : g->ammo + 16);
        doom_spawn_wave(g);
    }

    doom_frame_prep(g);
}

// Procedural 16x16 wall texture sampler
static uint16_t doom_wall_tex(uint8_t tile, int u, int v) {
    u &= 15;
    v &= 15;
    if (tile == 1) {
        // Red brick with mortar
        bool mortar = (v == 0 || v == 4 || v == 8 || v == 12);
        int shift = (v & 4) ? 4 : 0;
        if (((u + shift) & 7) == 0) mortar = true;
        if (mortar) return 0x4A28; // dark mortar
        int hash = ((u * 7 + v * 13) & 15);
        return doom_rgb565(150 + hash * 2, 42 + hash, 32 + hash);
    } else if (tile == 2) {
        // Tech / UAC metal panel with cyan/amber indicator strip
        if (u == 0 || u == 15 || v == 0 || v == 15) return 0x39E7; // bevel dark
        if (u == 1 || v == 1) return 0x8C71; // bevel highlight
        if (v == 7 || v == 8) {
            return ((u >= 4 && u <= 11) && (u & 1)) ? 0x07FF : 0x1A68; // cyan LED strip
        }
        if ((u == 3 || u == 12) && (v == 3 || v == 12)) return 0xBDF7; // rivets
        return ((u ^ v) & 2) ? 0x5AEB : 0x632C;
    } else {
        // Dark dungeon stone with moss specks
        bool seam = (v == 0 || v == 8 || ((u + (v >= 8 ? 8 : 0)) & 15) == 0);
        if (seam) return 0x2104;
        int n = (u * 11 + v * 5) & 15;
        if (v >= 12 && (n & 3) == 0) return 0x2B44; // moss
        return doom_rgb565(72 + n * 2, 76 + n * 2, 82 + n * 2);
    }
}

// Procedural 16x16 sprite pixel sampler (returns 0x0001 as transparent sentinel)
static uint16_t doom_spr_tex(uint8_t kind, int u, int v) {
    if (u < 0 || u > 15 || v < 0 || v > 15) return 1;
    if (kind == DOOM_ENT_IMP || kind == DOOM_ENT_DEMON) {
        bool demon = (kind == DOOM_ENT_DEMON);
        uint16_t body = demon ? 0xC186 : 0x9263; // crimson vs brown
        uint16_t dark = demon ? 0x7083 : 0x5141;
        // Horns (v=1..2)
        if (v <= 2 && (u == 4 || u == 11 || (v == 2 && (u == 5 || u == 10)))) return 0xDEFB;
        // Head (v=2..6, u=5..10)
        if (v >= 2 && v <= 6 && u >= 5 && u <= 10) {
            if (v == 4 && (u == 6 || u == 9)) return 0xFFE0; // glowing yellow eyes
            if (v == 6 && u >= 6 && u <= 9) return 0xF800;  // mouth
            return (u == 5 || u == 10) ? dark : body;
        }
        // Torso & arms (v=7..11, u=3..12)
        if (v >= 7 && v <= 11 && u >= 3 && u <= 12) {
            if (v >= 9 && (u == 4 || u == 11)) return 1; // gap between arm and torso
            return (u <= 4 || u >= 11) ? dark : body;
        }
        // Legs (v=12..15, u=4..6 and 9..11)
        if (v >= 12 && ((u >= 4 && u <= 6) || (u >= 9 && u <= 11))) {
            return (v == 15) ? 0x3186 : dark;
        }
        return 1;
    } else if (kind == DOOM_ENT_MEDKIT) {
        if (v < 8 || u < 3 || u > 12) return 1;
        if (v == 8 || v == 15 || u == 3 || u == 12) return 0x8410;
        if ((u >= 7 && u <= 8 && v >= 10 && v <= 13) ||
            (v >= 11 && v <= 12 && u >= 6 && u <= 9)) return 0xF800; // red cross
        return 0xFFFF;
    } else { // DOOM_ENT_AMMO
        if (v < 8 || u < 3 || u > 12) return 1;
        if (v == 8 || v == 15 || u == 3 || u == 12) return 0x31A2;
        if (v == 10 || v == 13) return 0xFEA0; // gold ammo bands
        return 0x5344; // olive crate
    }
}

// Minimal 5x7 font for HUD digits and labels (no external font dependency)
static uint8_t doom_glyph_row(char c, int row) {
    static const uint8_t dig[10][7] = {
        {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, // 0
        {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, // 1
        {0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}, // 2
        {0x0E,0x11,0x01,0x06,0x01,0x11,0x0E}, // 3
        {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, // 4
        {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}, // 5
        {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, // 6
        {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}, // 7
        {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, // 8
        {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}, // 9
    };
    if (row < 0 || row > 6) return 0;
    if (c >= '0' && c <= '9') return dig[c - '0'][row];
    switch (c) {
        case 'H': return (const uint8_t[]){0x11,0x11,0x11,0x1F,0x11,0x11,0x11}[row];
        case 'P': return (const uint8_t[]){0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}[row];
        case 'A': return (const uint8_t[]){0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}[row];
        case 'M': return (const uint8_t[]){0x11,0x1B,0x15,0x15,0x11,0x11,0x11}[row];
        case 'O': return (const uint8_t[]){0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}[row];
        case 'K': return (const uint8_t[]){0x11,0x12,0x14,0x18,0x14,0x12,0x11}[row];
        case 'I': return (const uint8_t[]){0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}[row];
        case 'L': return (const uint8_t[]){0x10,0x10,0x10,0x10,0x10,0x10,0x1F}[row];
        case 'S': return (const uint8_t[]){0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}[row];
        case 'C': return (const uint8_t[]){0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}[row];
        case 'R': return (const uint8_t[]){0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}[row];
        case 'D': return (const uint8_t[]){0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}[row];
        case 'E': return (const uint8_t[]){0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}[row];
        default: return 0;
    }
}

static void doom_draw_str(band_t *b, int x, int y, const char *s, uint16_t fg) {
    for (; *s; s++, x += 6) {
        for (int r = 0; r < 7; r++) {
            int sy = y + r;
            if (sy < b->y0 || sy >= b->y0 + b->h) continue;
            uint8_t bits = doom_glyph_row(*s, r);
            uint16_t *row = b->px + (sy - b->y0) * LCD_W;
            for (int c = 0; c < 5; c++) {
                int sx = x + c;
                if (sx >= 0 && sx < LCD_W && (bits & (1u << (4 - c)))) {
                    row[sx] = fg;
                }
            }
        }
    }
}

static void doom_draw_num(band_t *b, int x, int y, int val, uint16_t fg) {
    char buf[8];
    int n = 0;
    if (val < 0) val = 0;
    if (val == 0) {
        buf[n++] = '0';
    } else {
        char tmp[8];
        int k = 0;
        while (val > 0 && k < 7) { tmp[k++] = (char)('0' + (val % 10)); val /= 10; }
        while (k > 0) buf[n++] = tmp[--k];
    }
    buf[n] = '\0';
    doom_draw_str(b, x, y, buf, fg);
}

static void doom_draw_weapon(const doom_t *g, band_t *b) {
    int bob_x = doom_cos(g->bob_phase) >> 5;           // -8..+8
    int bob_y = (doom_sin(g->bob_phase * 2) >> 6) + 4; // 0..8
    int base_x = LCD_W / 2 + bob_x;
    int base_y = DOOM_VIEW_H - 54 + bob_y + g->recoil * 2;

    for (int ry = 0; ry < b->h; ry++) {
        int y = b->y0 + ry;
        if (y >= DOOM_VIEW_H) continue;
        int wy = y - base_y;
        uint16_t *row = b->px + ry * LCD_W;

        // Muzzle flash burst above barrel
        if (g->flash > 0 && wy >= -22 && wy < 4) {
            int r = 18 - (wy < -8 ? (-8 - wy) : (wy + 8)) / 2;
            for (int dx = -r; dx <= r; dx++) {
                int x = base_x + dx;
                if (x >= 0 && x < LCD_W) {
                    int d2 = dx * dx + (wy + 8) * (wy + 8);
                    if (d2 < 90) row[x] = 0xFFFF;
                    else if (d2 < 220) row[x] = 0xFFE0;
                    else if (d2 < 340) row[x] = 0xFC00;
                }
            }
        }

        if (wy < 0 || wy >= 64) continue;
        // Plasma/pistol silhouette
        int half_w = 0;
        if (wy < 12) half_w = 7;          // barrel tip
        else if (wy < 28) half_w = 11;    // upper slide
        else if (wy < 40) half_w = 18;    // receiver
        else half_w = 24;                 // grip / lower frame

        for (int dx = -half_w; dx <= half_w; dx++) {
            int x = base_x + dx;
            if (x < 0 || x >= LCD_W) continue;
            uint16_t c;
            int adx = dx < 0 ? -dx : dx;
            if (wy < 4 && adx < 4) c = 0x1082;             // muzzle bore
            else if (wy >= 14 && wy <= 24 && adx <= 3) c = (g->flash > 0) ? 0x07FF : 0x04DF; // plasma coil
            else if (adx >= half_w - 2) c = 0x2945;        // dark edge
            else if (dx < 0) c = 0x7BEF;                   // lit left bevel
            else c = 0x4A49;                               // shaded right bevel
            row[x] = c;
        }
    }
}

void doom_draw(const doom_t *g, band_t *b) {
    int y_end = b->y0 + b->h;
    int half_view = DOOM_VIEW_H / 2;

    // 1. Ceiling, walls, and floor
    for (int ry = 0; ry < b->h; ry++) {
        int y = b->y0 + ry;
        uint16_t *row = b->px + ry * LCD_W;

        if (y >= DOOM_VIEW_H) {
            // HUD background
            uint16_t bg = (y == DOOM_VIEW_H) ? 0x8410 : ((y & 1) ? 0x18C3 : 0x2104);
            for (int x = 0; x < LCD_W; x++) row[x] = bg;
            continue;
        }

        // Ceiling / floor gradient colors for this scanline
        uint16_t bg_c;
        if (y < half_view) {
            int k = half_view - y; // 1..108
            bg_c = doom_rgb565(18 + (k >> 2), 10 + (k >> 3), 16 + (k >> 3));
        } else {
            int k = y - half_view; // 0..107
            bg_c = doom_rgb565(28 + (k >> 1), 22 + (k >> 2), 18 + (k >> 2));
        }

        for (int x = 0; x < LCD_W; x++) {
            int h = g->col_h[x];
            int top = half_view - (h >> 1);
            int bot = top + h;
            if (y < top || y >= bot) {
                row[x] = bg_c;
            } else {
                int v = ((y - top) * 16) / h;
                uint8_t info = g->col_info[x];
                uint16_t c = doom_wall_tex(info & 0x0F, g->col_u[x], v);
                if (info & 0x10) c = (uint16_t)((c >> 1) & 0x7BEF);
                // Distance fog shading
                int shade = 320 - (g->zbuf[x] >> 3);
                if (shade < 48) shade = 48;
                if (shade > 256) shade = 256;
                row[x] = doom_shade(c, shade);
            }
        }
    }

    // 2. Sprites (sorted far-to-near, clipped against zbuf)
    for (int i = 0; i < g->spr_n; i++) {
        const doom_spr_t *sp = &g->spr[i];
        const doom_ent_t *e = &g->ent[sp->ent_idx];
        int top = half_view - sp->half_h;
        int bot = half_view + sp->half_h;
        if (bot <= b->y0 || top >= y_end || top >= DOOM_VIEW_H) continue;

        int spr_h = sp->half_h * 2;
        if (spr_h <= 0) continue;
        int x0 = sp->sx - sp->half_h;
        int x1 = sp->sx + sp->half_h;
        if (x0 < 0) x0 = 0;
        if (x1 > LCD_W) x1 = LCD_W;

        int shade = 320 - (sp->dist >> 3);
        if (shade < 64) shade = 64;
        if (shade > 256) shade = 256;

        int y0 = top < b->y0 ? b->y0 : top;
        int y1 = bot > y_end ? y_end : bot;
        if (y1 > DOOM_VIEW_H) y1 = DOOM_VIEW_H;

        for (int y = y0; y < y1; y++) {
            int v = ((y - top) * 16) / spr_h;
            uint16_t *row = b->px + (y - b->y0) * LCD_W;
            for (int x = x0; x < x1; x++) {
                if (sp->dist >= g->zbuf[x]) continue;
                int u = ((x - (sp->sx - sp->half_h)) * 16) / spr_h;
                uint16_t c = doom_spr_tex(e->kind, u, v);
                if (c == 1) continue; // transparent
                row[x] = e->hit_flash ? 0xFFFF : doom_shade(c, shade);
            }
        }
    }

    // 3. First-person weapon
    doom_draw_weapon(g, b);

    // 4. Center crosshair
    int cx = LCD_W / 2, cy = half_view;
    uint16_t cross_c = g->aim_target ? 0xF800 : 0x07E0;
    for (int d = -5; d <= 5; d++) {
        if (d >= -1 && d <= 1) continue;
        if (cy >= b->y0 && cy < y_end) {
            b->px[(cy - b->y0) * LCD_W + (cx + d)] = cross_c;
        }
        int yy = cy + d;
        if (yy >= b->y0 && yy < y_end) {
            b->px[(yy - b->y0) * LCD_W + cx] = cross_c;
        }
    }

    // 5. Hurt flash red border
    if (g->hurt_flash > 0) {
        for (int ry = 0; ry < b->h; ry++) {
            int y = b->y0 + ry;
            if (y >= DOOM_VIEW_H) continue;
            uint16_t *row = b->px + ry * LCD_W;
            if (y < 4 || y >= DOOM_VIEW_H - 4) {
                for (int x = 0; x < LCD_W; x++) row[x] = 0xF800;
            } else {
                for (int x = 0; x < 4; x++) {
                    row[x] = 0xF800;
                    row[LCD_W - 1 - x] = 0xF800;
                }
            }
        }
    }

    // 6. HUD bar (y = 216..239)
    if (y_end > DOOM_VIEW_H) {
        // HP label + bar + number
        doom_draw_str(b, 8, 224, "HP", 0xF800);
        int bar_w = (g->hp * 56) / 100;
        gfx_rect(b, 26, 224, 58, 7, 0x3186);
        if (bar_w > 0) gfx_rect(b, 27, 225, bar_w, 5, g->hp > 30 ? 0x07E0 : 0xF800);
        doom_draw_num(b, 88, 224, g->hp, 0xFFFF);

        // AMMO
        doom_draw_str(b, 126, 224, "AMMO", 0xFEA0);
        doom_draw_num(b, 154, 224, g->ammo, 0xFFE0);

        // KILLS & SCORE
        doom_draw_str(b, 188, 224, "KILLS", 0x07E0);
        doom_draw_num(b, 222, 224, g->kills, 0xFFFF);

        doom_draw_str(b, 250, 224, "SCR", 0x07FF);
        doom_draw_num(b, 272, 224, g->score, 0xFFFF);

        if (g->game_over) {
            doom_draw_str(b, 128, 218, "DEAD", 0xF800);
        }
    }
}
