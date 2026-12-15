// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NES_H
#define NES_H

#include "../ui/gfx.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Standard NES controller bitmask (for nes_frame pad argument)
#define NES_BTN_A      (1u << 0)
#define NES_BTN_B      (1u << 1)
#define NES_BTN_SELECT (1u << 2)
#define NES_BTN_START  (1u << 3)
#define NES_BTN_UP     (1u << 4)
#define NES_BTN_DOWN   (1u << 5)
#define NES_BTN_LEFT   (1u << 6)
#define NES_BTN_RIGHT  (1u << 7)

// DMT-99 key bitmasks (hw/keys.c)
#define NES_K_AUTO  (1u << 0) // A / Jump
#define NES_K_V     (1u << 1) // Right
#define NES_K_NCV   (1u << 2) // Down
#define NES_K_HOLD  (1u << 3) // Up
#define NES_K_A     (1u << 4) // Left
#define NES_K_POWER (1u << 5) // Power off (held >= 1000 ms)

#define NES_SCREEN_W 256
#define NES_SCREEN_H 240
#define NES_X_OFF    32 // centered on 320px LCD (32..287)

typedef struct {
    // 6502 CPU registers
    uint8_t a, x, y, sp, p;
    uint16_t pc;
    uint32_t cycles;
    uint32_t nmi_count;

    // 2 KB internal CPU RAM
    uint8_t ram[2048];

    // PPU state & memory (2 KB nametable VRAM, 256 B OAM, 32 B palette)
    uint8_t vram[2048];
    uint8_t oam[256];
    uint8_t pal[32];

    uint8_t ppuctrl;
    uint8_t ppumask;
    uint8_t ppustatus;
    uint8_t oamaddr;
    uint8_t scroll_x;
    uint8_t scroll_y;
    uint16_t vram_addr;
    uint8_t ppu_latch;     // $2005/$2006 write toggle (0 or 1)
    uint8_t ppu_read_buf;  // $2007 delayed read buffer

    // Controller 1
    uint8_t pad;           // current latched button state
    uint8_t pad_shift;     // shift register for $4016 reads
    uint8_t pad_strobe;

    // Cartridge (Mapper 0 NROM or built-in ROM)
    const uint8_t *prg;
    const uint8_t *chr;
    uint16_t prg_mask;     // 0x3FFF (16 KB) or 0x7FFF (32 KB)
    uint8_t mirror_v;      // 1 = vertical mirroring, 0 = horizontal
    bool use_builtin;
    bool loaded;

    // Minimal 1-bit APU (Pulse 1 & 2 -> PWM buzzer frekansı)
    uint16_t p1_timer, p2_timer, audio_hz;
    uint8_t p1_vol, p2_vol, p1_len, p2_len, apu_en;
    // Sprite-0 mid-frame scroll split (HUD sabit, oyun dünyası kayar)
    uint8_t split_y, top_scroll_x, top_nt;
    uint8_t world_scroll_x, world_scroll_y, world_nt;
} nes_t;

extern const uint8_t nes_builtin_rom[];
extern const size_t nes_builtin_rom_len;

void nes_reset(nes_t *n);
bool nes_load_ines(nes_t *n, const uint8_t *rom, size_t len);
bool nes_load_builtin(nes_t *n);
int  nes_cpu_step(nes_t *n);
void nes_nmi(nes_t *n);
void nes_frame(nes_t *n, uint8_t pad);
void nes_draw(const nes_t *n, band_t *b);

#endif
