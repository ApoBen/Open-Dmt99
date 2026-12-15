// SPDX-License-Identifier: GPL-3.0-or-later
#include "../game/doom.c"
#include "../game/nes.c"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void test_doom(void) {
    assert(sizeof(doom_t) < 8192);

    doom_t g;
    doom_init(&g);
    assert(g.hp == 100);
    assert(g.ammo > 0);
    assert(g.kills == 0);
    assert(g.ent[0].hp > 0);
    assert(g.aim_target); // Enemy 0 is directly ahead

    // Movement forward and backward
    int16_t x0 = g.px;
    doom_step(&g, DOOM_K_HOLD, 50);
    assert(g.px > x0);
    int16_t x1 = g.px;
    doom_step(&g, DOOM_K_NCV, 50);
    assert(g.px < x1);

    // Turning left and right
    uint8_t a0 = g.angle;
    doom_step(&g, DOOM_K_V, 50);
    assert(g.angle != a0);
    doom_step(&g, DOOM_K_A, 50);
    assert(g.angle == a0);

    // Wall collision: run backwards into West wall (tile x=0)
    doom_init(&g);
    for (int i = 0; i < 80; i++) doom_step(&g, DOOM_K_NCV, 33);
    assert(g.px >= 256); // cannot enter wall tile 0

    // Firing & enemy hit/kill
    doom_init(&g);
    uint8_t ammo0 = g.ammo;
    uint8_t hp0 = g.ent[0].hp;
    doom_step(&g, DOOM_K_AUTO, 33);
    assert(g.ammo == ammo0 - 1);
    assert(g.beep_ms > 0);
    assert(g.ent[0].hp < hp0);

    // Wait cooldown and fire second shot to kill Imp (50 HP -> 25 -> 0)
    for (int i = 0; i < 10; i++) doom_step(&g, 0, 33);
    doom_step(&g, DOOM_K_AUTO, 33);
    assert(g.ent[0].hp == 0);
    assert(g.kills >= 1);
    assert(g.score >= 100);

    // Band rendering consistency (24 px vs 12 px bands) & non-blank check
    uint16_t *fb24 = malloc(LCD_W * LCD_H * sizeof(uint16_t));
    uint16_t *fb12 = malloc(LCD_W * LCD_H * sizeof(uint16_t));
    assert(fb24 && fb12);

    for (int y = 0; y < LCD_H; y += 24) {
        band_t b = { fb24 + y * LCD_W, y, 24 };
        doom_draw(&g, &b);
    }
    for (int y = 0; y < LCD_H; y += 12) {
        band_t b = { fb12 + y * LCD_W, y, 12 };
        doom_draw(&g, &b);
    }
    assert(memcmp(fb24, fb12, LCD_W * LCD_H * sizeof(uint16_t)) == 0);

    int non_black = 0;
    for (int i = 0; i < LCD_W * LCD_H; i++) {
        if (fb24[i] != 0) non_black++;
    }
    assert(non_black > LCD_W * LCD_H / 2);

    free(fb24);
    free(fb12);
    puts("test_doom OK");
}

static void test_nes_builtin(void) {
    assert(sizeof(nes_t) < 16384);

    nes_t n;
    assert(nes_load_builtin(&n));
    assert(n.pc == 0x8000);

    // Run 10 frames with no input
    for (int i = 0; i < 10; i++) nes_frame(&n, 0);
    assert(n.nmi_count >= 10);
    assert(n.pc == 0x8109); // resting in main idle loop after NMI RTI
    assert((n.ppumask & 0x18) == 0x18); // BG + Sprites enabled

    // Verify "OPEN-DMT99 NES" banner written to nametable at $2049
    const char *banner = "OPEN-DMT99 NES";
    for (int i = 0; i < 14; i++) {
        assert(n.vram[0x0049 + i] == (uint8_t)banner[i]);
    }

    // Verify OAM sprite 0 responds to Right, Left, Down, Up, A (Jump)
    uint8_t sx0 = n.oam[3];
    uint8_t sy0 = n.oam[0];
    assert(sx0 == 0x78 && sy0 == 0x78);

    // Move Right for 5 frames (remember OAM DMA happens at start of NMI, so 1-frame pipeline)
    for (int i = 0; i < 5; i++) nes_frame(&n, NES_BTN_RIGHT);
    nes_frame(&n, 0);
    assert(n.oam[3] > sx0);

    // Move Left back
    uint8_t sx_right = n.oam[3];
    for (int i = 0; i < 5; i++) nes_frame(&n, NES_BTN_LEFT);
    nes_frame(&n, 0);
    assert(n.oam[3] < sx_right);

    // Move Down
    for (int i = 0; i < 5; i++) nes_frame(&n, NES_BTN_DOWN);
    nes_frame(&n, 0);
    assert(n.oam[0] > sy0);

    // Move Up
    uint8_t sy_down = n.oam[0];
    for (int i = 0; i < 5; i++) nes_frame(&n, NES_BTN_UP);
    nes_frame(&n, 0);
    assert(n.oam[0] < sy_down);

    // Jump (A button)
    uint8_t sy_prejump = n.oam[0];
    nes_frame(&n, NES_BTN_A);
    nes_frame(&n, 0);
    assert(n.oam[0] < sy_prejump);

    // Band rendering consistency (24 px vs 12 px bands) & non-blank check
    uint16_t *fb24 = malloc(LCD_W * LCD_H * sizeof(uint16_t));
    uint16_t *fb12 = malloc(LCD_W * LCD_H * sizeof(uint16_t));
    assert(fb24 && fb12);

    for (int y = 0; y < LCD_H; y += 24) {
        band_t b = { fb24 + y * LCD_W, y, 24 };
        nes_draw(&n, &b);
    }
    for (int y = 0; y < LCD_H; y += 12) {
        band_t b = { fb12 + y * LCD_W, y, 12 };
        nes_draw(&n, &b);
    }
    assert(memcmp(fb24, fb12, LCD_W * LCD_H * sizeof(uint16_t)) == 0);

    // Verify border pixels and non-blank NES screen content
    assert(fb24[0] == 0x0841);
    assert(fb24[LCD_W - 1] == 0x0841);
    int screen_lit = 0;
    for (int y = 0; y < NES_SCREEN_H; y++) {
        for (int x = NES_X_OFF; x < NES_X_OFF + NES_SCREEN_W; x++) {
            if (fb24[y * LCD_W + x] != 0) screen_lit++;
        }
    }
    assert(screen_lit > 4000); // walls, platform, banner, sprites

    free(fb24);
    free(fb12);
    puts("test_nes_builtin OK");
}

static void test_nes_ines_loader(void) {
    nes_t n;
    // Reject invalid header
    uint8_t bad[16] = {0};
    assert(!nes_load_ines(&n, bad, sizeof(bad)));

    // Build a valid Mapper 0 iNES ROM (16 B header + 16 KB PRG + 8 KB CHR)
    size_t rom_len = 16 + 16384 + 8192;
    uint8_t *rom = calloc(1, rom_len);
    assert(rom);
    rom[0] = 'N'; rom[1] = 'E'; rom[2] = 'S'; rom[3] = 0x1A;
    rom[4] = 1; // 1x16KB PRG
    rom[5] = 1; // 1x8KB CHR

    // Tiny 6502 test program at $8000:
    // JSR $8010; STA $00; JMP $8005
    // $8010: LDA #$20; CLC; ADC #$05; SEC; SBC #$03; RTS  (result = $22 = 34)
    uint8_t *prg = rom + 16;
    prg[0x0000] = 0x20; prg[0x0001] = 0x10; prg[0x0002] = 0x80; // JSR $8010
    prg[0x0003] = 0x85; prg[0x0004] = 0x00;                     // STA $00
    prg[0x0005] = 0x4C; prg[0x0006] = 0x05; prg[0x0007] = 0x80; // JMP $8005

    prg[0x0010] = 0xA9; prg[0x0011] = 0x20; // LDA #$20
    prg[0x0012] = 0x18;                     // CLC
    prg[0x0013] = 0x69; prg[0x0014] = 0x05; // ADC #$05
    prg[0x0015] = 0x38;                     // SEC
    prg[0x0016] = 0xE9; prg[0x0017] = 0x03; // SBC #$03
    prg[0x0018] = 0x60;                     // RTS

    // RESET vector at $BFFC ($3FFC in 16KB PRG)
    prg[0x3FFC] = 0x00; prg[0x3FFD] = 0x80;

    assert(nes_load_ines(&n, rom, rom_len));
    for (int i = 0; i < 20; i++) nes_cpu_step(&n);
    assert(n.ram[0x00] == 0x22);
    assert(n.pc == 0x8005);

    free(rom);
    puts("test_nes_ines_loader OK");
}

int main(void) {
    test_doom();
    test_nes_builtin();
    test_nes_ines_loader();
    puts("test_game ALL OK");
    return 0;
}
