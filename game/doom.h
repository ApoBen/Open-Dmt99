// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DOOM_H
#define DOOM_H

#include "../ui/gfx.h"
#include <stdbool.h>
#include <stdint.h>

#define DOOM_MAP_W 16
#define DOOM_MAP_H 16
#define DOOM_VIEW_H 216
#define DOOM_MAX_ENT 12

// DMT-99 key bitmasks (hw/keys.c)
#define DOOM_K_AUTO  (1u << 0) // Fire
#define DOOM_K_V     (1u << 1) // Turn right
#define DOOM_K_NCV   (1u << 2) // Backward
#define DOOM_K_HOLD  (1u << 3) // Forward
#define DOOM_K_A     (1u << 4) // Turn left
#define DOOM_K_POWER (1u << 5) // Power off (held >= 1000 ms)

typedef enum {
    DOOM_ENT_NONE = 0,
    DOOM_ENT_IMP,
    DOOM_ENT_DEMON,
    DOOM_ENT_MEDKIT,
    DOOM_ENT_AMMO
} doom_ent_kind_t;

typedef struct {
    int16_t x, y;       // Q8.8 world coordinates (1 tile = 256)
    uint8_t kind;       // doom_ent_kind_t
    uint8_t hp;         // 0 = dead / collected
    uint8_t hit_flash;  // frames remaining of white flash
    uint8_t ai_cd;      // AI attack/move cooldown
} doom_ent_t;

typedef struct {
    int16_t sx;         // projected screen center X
    int16_t dist;       // perpendicular depth (Q8.8)
    int16_t half_h;     // half height in pixels
    uint8_t ent_idx;    // index into ent[]
} doom_spr_t;

typedef struct {
    // Player state (Q8.8 position, angle 0..255)
    int16_t px, py;
    uint8_t angle;
    uint8_t hp;
    uint8_t ammo;
    uint8_t wave;
    uint16_t kills;
    uint16_t score;

    // Weapon & feedback state
    uint8_t prev_keys;
    uint8_t recoil;
    uint8_t flash;
    uint8_t hurt_flash;
    uint8_t bob_phase;
    uint16_t fire_cd;
    uint16_t beep_ms;   // buzzer SFX duration requested (>0 = sound)
    bool aim_target;    // crosshair currently over live enemy
    bool game_over;

    // Entities
    doom_ent_t ent[DOOM_MAX_ENT];

    // Per-frame precomputed raycast & sprite data (computed in doom_frame_prep)
    int16_t zbuf[LCD_W];       // perpendicular wall distance (Q8.8)
    int16_t col_h[LCD_W];      // projected wall height (pixels)
    uint8_t col_u[LCD_W];      // wall texture U (0..15)
    uint8_t col_info[LCD_W];   // bits 0..3: tile type, bit 4: side shade
    doom_spr_t spr[DOOM_MAX_ENT];
    uint8_t spr_n;
} doom_t;

void doom_init(doom_t *g);
void doom_frame_prep(doom_t *g);
void doom_step(doom_t *g, uint8_t keys, uint32_t dt_ms);
void doom_draw(const doom_t *g, band_t *b);

#endif
