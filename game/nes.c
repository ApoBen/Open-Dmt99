// SPDX-License-Identifier: GPL-3.0-or-later
#include "nes.h"

// 6502 status flags
#define NES_F_C 0x01u
#define NES_F_Z 0x02u
#define NES_F_I 0x04u
#define NES_F_D 0x08u
#define NES_F_B 0x10u
#define NES_F_U 0x20u
#define NES_F_V 0x40u
#define NES_F_N 0x80u

// Authentic 64-color 2C02 NES palette in RGB565
static const uint16_t nes_pal565[64] = {
    0x630C, 0x0130, 0x0096, 0x3814, 0x680E, 0x8004, 0x7880, 0x5980,
    0x3240, 0x0A80, 0x02A0, 0x0284, 0x020C, 0x0000, 0x0000, 0x0000,
    0xAD55, 0x035A, 0x223E, 0x695E, 0xA8D7, 0xC0CA, 0xC1C0, 0xA2C0,
    0x73C0, 0x2C60, 0x04A0, 0x0488, 0x0413, 0x0000, 0x0000, 0x0000,
    0xFFFF, 0x45DF, 0x6CDF, 0xA3FF, 0xE3BF, 0xFBB6, 0xFC0B, 0xFD04,
    0xDE20, 0x8EC2, 0x4EE8, 0x3F12, 0x3EDD, 0x4208, 0x0000, 0x0000,
    0xFFFF, 0xB6FF, 0xC63F, 0xDE1F, 0xF61F, 0xFE1B, 0xFE55, 0xFED1,
    0xEF50, 0xCF91, 0xB7B5, 0xAFBA, 0xAFBF, 0xB596, 0x0000, 0x0000,
};

// Built-in iNES Mapper-0 homebrew ROM:
// 16-byte iNES header + 558-byte 6502 PRG payload ($8000..$822D).
// RESET = $8000, NMI = $8120, IRQ = $81E9, PALETTE = $8200, BANNER = $8220.
const uint8_t nes_builtin_rom[] = {
    // iNES header (16 bytes): 1x16KB PRG, 1x8KB CHR, Mapper 0, Horizontal mirror
    'N', 'E', 'S', 0x1A, 0x01, 0x01, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,

    // $8000: RESET
    0x78,                   // SEI
    0xD8,                   // CLD
    0xA2, 0xFF,             // LDX #$FF
    0x9A,                   // TXS
    0xA9, 0x00,             // LDA #$00
    0x8D, 0x00, 0x20,       // STA $2000
    0x8D, 0x01, 0x20,       // STA $2001

    // $800D: Load 32-byte palette ($8200 -> $3F00)
    0xAD, 0x02, 0x20,       // LDA $2002
    0xA9, 0x3F,             // LDA #$3F
    0x8D, 0x06, 0x20,       // STA $2006
    0xA9, 0x00,             // LDA #$00
    0x8D, 0x06, 0x20,       // STA $2006
    0xA2, 0x00,             // LDX #$00
    // $801C: pal_loop
    0xBD, 0x00, 0x82,       // LDA $8200,X
    0x8D, 0x07, 0x20,       // STA $2007
    0xE8,                   // INX
    0xE0, 0x20,             // CPX #$20
    0xD0, 0xF5,             // BNE $801C

    // $8027: Clear nametable + attributes ($2000..$23FF, 1024 bytes)
    0xA9, 0x20,             // LDA #$20
    0x8D, 0x06, 0x20,       // STA $2006
    0xA9, 0x00,             // LDA #$00
    0x8D, 0x06, 0x20,       // STA $2006
    0xA0, 0x04,             // LDY #$04
    0xA2, 0x00,             // LDX #$00
    0xA9, 0x00,             // LDA #$00
    // $8037: clr_loop
    0x8D, 0x07, 0x20,       // STA $2007
    0xE8,                   // INX
    0xD0, 0xFA,             // BNE $8037
    0x88,                   // DEY
    0xD0, 0xF7,             // BNE $8037

    // $8040: Top wall (row 0, 32 tiles of $01)
    0xA9, 0x20, 0x8D, 0x06, 0x20,
    0xA9, 0x00, 0x8D, 0x06, 0x20,
    0xA2, 0x20, 0xA9, 0x01,
    0x8D, 0x07, 0x20, 0xCA, 0xD0, 0xFA,

    // $8054: Bottom wall (row 28, $2380, 32 tiles of $01)
    0xA9, 0x23, 0x8D, 0x06, 0x20,
    0xA9, 0x80, 0x8D, 0x06, 0x20,
    0xA2, 0x20, 0xA9, 0x01,
    0x8D, 0x07, 0x20, 0xCA, 0xD0, 0xFA,

    // $8068: Inner platform (row 20, $2288, 16 tiles of $03)
    0xA9, 0x22, 0x8D, 0x06, 0x20,
    0xA9, 0x88, 0x8D, 0x06, 0x20,
    0xA2, 0x10, 0xA9, 0x03,
    0x8D, 0x07, 0x20, 0xCA, 0xD0, 0xFA,

    // $807C: Vertical walls (+32 VRAM increment)
    0xA9, 0x04, 0x8D, 0x00, 0x20,
    // Left wall ($2020, 27 rows)
    0xA9, 0x20, 0x8D, 0x06, 0x20,
    0xA9, 0x20, 0x8D, 0x06, 0x20,
    0xA2, 0x1B, 0xA9, 0x01,
    0x8D, 0x07, 0x20, 0xCA, 0xD0, 0xFA,
    // Right wall ($203F, 27 rows)
    0xA9, 0x20, 0x8D, 0x06, 0x20,
    0xA9, 0x3F, 0x8D, 0x06, 0x20,
    0xA2, 0x1B, 0xA9, 0x01,
    0x8D, 0x07, 0x20, 0xCA, 0xD0, 0xFA,

    // $80A9: Restore +1 increment, draw "OPEN-DMT99 NES" at $2049
    0xA9, 0x00, 0x8D, 0x00, 0x20,
    0xA9, 0x20, 0x8D, 0x06, 0x20,
    0xA9, 0x49, 0x8D, 0x06, 0x20,
    0xA2, 0x00,
    // $80BA: ban_loop
    0xBD, 0x20, 0x82,       // LDA $8220,X
    0x8D, 0x07, 0x20,       // STA $2007
    0xE8,                   // INX
    0xE0, 0x0E,             // CPX #$0E
    0xD0, 0xF5,             // BNE $80BA

    // $80C5: Set top attribute row ($23C0..$23C7) to palette 1 ($55)
    0xA9, 0x23, 0x8D, 0x06, 0x20,
    0xA9, 0xC0, 0x8D, 0x06, 0x20,
    0xA2, 0x08, 0xA9, 0x55,
    0x8D, 0x07, 0x20, 0xCA, 0xD0, 0xFA,

    // $80D9: Reset scroll to (0, 0)
    0xA9, 0x00, 0x8D, 0x05, 0x20, 0x8D, 0x05, 0x20,

    // $80E1: Init zero-page vars ($00=x, $01=y, $02=vy, $03=frame, $04=cx, $05=cy, $06=jump)
    0xA9, 0x78, 0x85, 0x00, 0x85, 0x01, 0x85, 0x05,
    0xA9, 0xB8, 0x85, 0x04,
    0xA9, 0x00, 0x85, 0x02, 0x85, 0x03, 0x85, 0x06,

    // $80F5: Clear OAM shadow page $0200..$02FF to $FF
    0xA2, 0x00, 0xA9, 0xFF,
    0x9D, 0x00, 0x02, 0xE8, 0xD0, 0xFA,

    // $80FF: Enable NMI + BG + Sprites, then idle loop
    0xA9, 0x80, 0x8D, 0x00, 0x20,
    0xA9, 0x1E, 0x8D, 0x01, 0x20,
    0x4C, 0x09, 0x81,       // $8109: JMP $8109

    // Padding $810C..$811F (20 bytes of NOP)
    0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA,
    0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA,

    // $8120: NMI handler
    0x48, 0x8A, 0x48, 0x98, 0x48, // PHA; TXA; PHA; TYA; PHA

    // $8125: OAM DMA from $0200
    0xA9, 0x00, 0x8D, 0x03, 0x20,
    0xA9, 0x02, 0x8D, 0x14, 0x40,

    // $812F: INC frame counter ($03)
    0xE6, 0x03,

    // $8131: Read controller 1 ($4016) into $07
    0xA9, 0x01, 0x8D, 0x16, 0x40,
    0xA9, 0x00, 0x8D, 0x16, 0x40,
    0xA2, 0x08,
    0xAD, 0x16, 0x40,       // $813D: LDA $4016
    0x4A,                   // LSR A
    0x26, 0x07,             // ROL $07
    0xCA,                   // DEX
    0xD0, 0xF7,             // BNE $813D

    // $8146: Right ($07 & $01)
    0xA5, 0x07, 0x29, 0x01, 0xF0, 0x0B,
    0xA5, 0x00, 0xC9, 0xE0, 0xB0, 0x05,
    0x18, 0x69, 0x02, 0x85, 0x00,

    // $8157: Left ($07 & $02)
    0xA5, 0x07, 0x29, 0x02, 0xF0, 0x0B,
    0xA5, 0x00, 0xC9, 0x18, 0x90, 0x05,
    0x38, 0xE9, 0x02, 0x85, 0x00,

    // $8168: Down ($07 & $04)
    0xA5, 0x07, 0x29, 0x04, 0xF0, 0x0B,
    0xA5, 0x01, 0xC9, 0xC8, 0xB0, 0x05,
    0x18, 0x69, 0x02, 0x85, 0x01,

    // $8179: Up ($07 & $08)
    0xA5, 0x07, 0x29, 0x08, 0xF0, 0x0B,
    0xA5, 0x01, 0xC9, 0x30, 0x90, 0x05,
    0x38, 0xE9, 0x02, 0x85, 0x01,

    // $818A: A / Jump ($07 & $80)
    0xA5, 0x07, 0x29, 0x80, 0xF0, 0x0C,
    0xA5, 0x06, 0xD0, 0x08,
    0xA9, 0xFA, 0x85, 0x02,
    0xA9, 0x01, 0x85, 0x06,

    // $819C: Apply jump velocity
    0xA5, 0x06, 0xF0, 0x15,
    0xA5, 0x01, 0x18, 0x65, 0x02, 0x85, 0x01,
    0xE6, 0x02,
    0xA5, 0x02, 0xC9, 0x07, 0xD0, 0x06,
    0xA9, 0x00, 0x85, 0x06, 0x85, 0x02,

    // $81B5: Update Sprite 0 (player) in $0200..$0203
    0xA5, 0x01, 0x8D, 0x00, 0x02,
    0xA5, 0x03, 0x4A, 0x4A, 0x4A, 0x29, 0x01, 0x09, 0x10, 0x8D, 0x01, 0x02,
    0xA9, 0x00, 0x8D, 0x02, 0x02,
    0xA5, 0x00, 0x8D, 0x03, 0x02,

    // $81D0: Update Sprite 1 (coin) in $0204..$0207
    0xA5, 0x05, 0x8D, 0x04, 0x02,
    0xA9, 0x12, 0x8D, 0x05, 0x02,
    0xA9, 0x01, 0x8D, 0x06, 0x02,
    0xA5, 0x04, 0x8D, 0x07, 0x02,

    // $81E4: Restore Y, X, A & RTI ($81E9)
    0x68, 0xA8, 0x68, 0xAA, 0x68, 0x40,

    // Padding $81EA..$81FF (22 bytes)
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,

    // $8200: PALETTE_DATA (32 bytes: 16 BG + 16 Sprite)
    0x0F, 0x06, 0x16, 0x37, // BG0: black, dark red, brick red, cream
    0x0F, 0x11, 0x28, 0x30, // BG1: black, blue, gold, white (banner)
    0x0F, 0x0A, 0x1A, 0x2A, // BG2: greens
    0x0F, 0x0C, 0x1C, 0x2C, // BG3: cyans
    0x0F, 0x16, 0x27, 0x30, // SP0: hero (red, orange, white)
    0x0F, 0x28, 0x38, 0x30, // SP1: coin (gold, yellow, white)
    0x0F, 0x12, 0x22, 0x30, // SP2: blue
    0x0F, 0x1A, 0x2A, 0x30, // SP3: green

    // $8220: BANNER_DATA (14 bytes): "OPEN-DMT99 NES"
    'O', 'P', 'E', 'N', '-', 'D', 'M', 'T', '9', '9', ' ', 'N', 'E', 'S'
};

const size_t nes_builtin_rom_len = sizeof(nes_builtin_rom);

// Compact 8x8 ASCII glyph rows for built-in CHR-ROM
static uint8_t nes_builtin_font(uint8_t ch, uint8_t row) {
    static const uint8_t d9[8] = {0x3C,0x66,0x66,0x3E,0x06,0x0C,0x38,0x00};
    switch (ch) {
        case '9': return d9[row];
        case '-': return (row == 3) ? 0x7E : 0x00;
        case 'D': return (const uint8_t[]){0x78,0x6C,0x66,0x66,0x66,0x6C,0x78,0x00}[row];
        case 'E': return (const uint8_t[]){0x7E,0x60,0x60,0x78,0x60,0x60,0x7E,0x00}[row];
        case 'M': return (const uint8_t[]){0x63,0x77,0x7F,0x6B,0x63,0x63,0x63,0x00}[row];
        case 'N': return (const uint8_t[]){0x66,0x76,0x7E,0x6E,0x66,0x66,0x66,0x00}[row];
        case 'O': return (const uint8_t[]){0x3C,0x66,0x66,0x66,0x66,0x66,0x3C,0x00}[row];
        case 'P': return (const uint8_t[]){0x7C,0x66,0x66,0x7C,0x60,0x60,0x60,0x00}[row];
        case 'S': return (const uint8_t[]){0x3C,0x66,0x60,0x3C,0x06,0x66,0x3C,0x00}[row];
        case 'T': return (const uint8_t[]){0x7E,0x18,0x18,0x18,0x18,0x18,0x18,0x00}[row];
        default: return 0;
    }
}

static uint8_t nes_builtin_chr(uint16_t addr) {
    uint8_t tile = (uint8_t)((addr >> 4) & 0xFF);
    uint8_t plane = (uint8_t)((addr >> 3) & 1);
    uint8_t r = (uint8_t)(addr & 7);

    if (tile == 0x01) { // Brick wall
        static const uint8_t p0[8] = {0xFF,0xEF,0xEF,0xEF,0xFF,0xFE,0xFE,0xFE};
        static const uint8_t p1[8] = {0x00,0xEE,0xEE,0x00,0x00,0xEE,0xEE,0x00};
        return plane ? p1[r] : p0[r];
    }
    if (tile == 0x03) { // Platform block
        static const uint8_t p0[8] = {0xFF,0x81,0xBD,0xA5,0xA5,0xBD,0x81,0xFF};
        static const uint8_t p1[8] = {0xFF,0xFF,0xC3,0xC3,0xC3,0xC3,0xFF,0xFF};
        return plane ? p1[r] : p0[r];
    }
    if (tile == 0x10 || tile == 0x11) { // Hero sprite (2 walk frames)
        static const uint8_t p0_a[8] = {0x3C,0x7E,0x5A,0x7E,0x3C,0x7E,0x66,0x42};
        static const uint8_t p0_b[8] = {0x3C,0x7E,0x5A,0x7E,0x3C,0x7E,0x3C,0x66};
        static const uint8_t p1[8]   = {0x3C,0x42,0x24,0x00,0x18,0x3C,0x24,0x00};
        if (plane) return p1[r];
        return (tile == 0x10) ? p0_a[r] : p0_b[r];
    }
    if (tile == 0x12) { // Coin / star sprite
        static const uint8_t p0[8] = {0x18,0x3C,0x7E,0x66,0x66,0x7E,0x3C,0x18};
        static const uint8_t p1[8] = {0x00,0x18,0x3C,0x3C,0x3C,0x3C,0x18,0x00};
        return plane ? p1[r] : p0[r];
    }
    uint8_t f = nes_builtin_font(tile, r);
    return f; // both planes set => bright color index 3
}

static uint8_t nes_prg_read(const nes_t *n, uint16_t addr) {
    if (n->use_builtin) {
        if (addr >= 0xFFFA) {
            static const uint8_t vec[6] = {
                0x20, 0x81, // NMI   = $8120
                0x00, 0x80, // RESET = $8000
                0xE9, 0x81  // IRQ   = $81E9
            };
            return vec[addr - 0xFFFA];
        }
        uint16_t off = (uint16_t)(addr & 0x3FFF);
        size_t payload_len = nes_builtin_rom_len - 16;
        return (off < payload_len) ? nes_builtin_rom[16 + off] : 0;
    }
    if (!n->prg) return 0;
    return n->prg[addr & n->prg_mask];
}

static uint8_t nes_chr_read(const nes_t *n, uint16_t addr) {
    addr &= 0x1FFF;
    if (n->use_builtin) return nes_builtin_chr(addr);
    return n->chr ? n->chr[addr] : 0;
}

// Nametable mirroring helper (2 KB VRAM)
static uint16_t nes_nt_mirror(const nes_t *n, uint16_t addr) {
    addr &= 0x0FFF;
    if (n->mirror_v) {
        // Vertical mirroring: $2000/$2800 -> 0..1023, $2400/$2C00 -> 1024..2047
        return (uint16_t)(addr & 0x07FF);
    } else {
        // Horizontal mirroring: $2000/$2400 -> 0..1023, $2800/$2C00 -> 1024..2047
        return (uint16_t)(((addr & 0x0800) >> 1) | (addr & 0x03FF));
    }
}

static uint8_t nes_pal_idx(uint16_t addr) {
    uint8_t idx = (uint8_t)(addr & 0x1F);
    if ((idx & 0x13) == 0x10) idx &= 0x0F; // mirror $3F10/$14/$18/$1C
    return idx;
}

static uint8_t nes_ppu_read_mem(const nes_t *n, uint16_t addr) {
    addr &= 0x3FFF;
    if (addr < 0x2000) return nes_chr_read(n, addr);
    if (addr < 0x3F00) return n->vram[nes_nt_mirror(n, addr)];
    return n->pal[nes_pal_idx(addr)];
}

static void nes_ppu_write_mem(nes_t *n, uint16_t addr, uint8_t val) {
    addr &= 0x3FFF;
    if (addr < 0x2000) return; // CHR-ROM read-only on NROM
    if (addr < 0x3F00) {
        n->vram[nes_nt_mirror(n, addr)] = val;
    } else {
        n->pal[nes_pal_idx(addr)] = (uint8_t)(val & 0x3F);
    }
}

static uint8_t nes_cpu_read(nes_t *n, uint16_t addr) {
    if (addr < 0x2000) {
        return n->ram[addr & 0x07FF];
    }
    if (addr < 0x4000) {
        switch (addr & 7) {
            case 2: { // $2002 PPUSTATUS
                uint8_t st = n->ppustatus;
                n->ppustatus &= (uint8_t)~0x80;
                n->ppu_latch = 0;
                return st;
            }
            case 4: // $2004 OAMDATA
                return n->oam[n->oamaddr];
            case 7: { // $2007 PPUDATA
                uint16_t a = n->vram_addr & 0x3FFF;
                uint8_t val = nes_ppu_read_mem(n, a);
                uint8_t ret;
                if (a >= 0x3F00) {
                    ret = val;
                    n->ppu_read_buf = n->vram[nes_nt_mirror(n, a)];
                } else {
                    ret = n->ppu_read_buf;
                    n->ppu_read_buf = val;
                }
                n->vram_addr = (uint16_t)(n->vram_addr + ((n->ppuctrl & 0x04) ? 32 : 1));
                return ret;
            }
            default:
                return 0;
        }
    }
    if (addr == 0x4016) {
        uint8_t bit = (uint8_t)(n->pad_shift & 1);
        if (!n->pad_strobe) {
            n->pad_shift = (uint8_t)((n->pad_shift >> 1) | 0x80);
        }
        return (uint8_t)(0x40 | bit);
    }
    if (addr >= 0x8000) {
        return nes_prg_read(n, addr);
    }
    return 0;
}

static void nes_cpu_write(nes_t *n, uint16_t addr, uint8_t val) {
    if (addr < 0x2000) {
        n->ram[addr & 0x07FF] = val;
        return;
    }
    if (addr < 0x4000) {
        switch (addr & 7) {
            case 0: // $2000 PPUCTRL
                n->ppuctrl = val;
                break;
            case 1: // $2001 PPUMASK
                n->ppumask = val;
                break;
            case 3: // $2003 OAMADDR
                n->oamaddr = val;
                break;
            case 4: // $2004 OAMDATA
                n->oam[n->oamaddr++] = val;
                break;
            case 5: // $2005 PPUSCROLL
                if (!n->ppu_latch) {
                    n->scroll_x = val;
                    n->ppu_latch = 1;
                } else {
                    n->scroll_y = val;
                    n->ppu_latch = 0;
                }
                break;
            case 6: // $2006 PPUADDR
                if (!n->ppu_latch) {
                    n->vram_addr = (uint16_t)((n->vram_addr & 0x00FF) | ((uint16_t)(val & 0x3F) << 8));
                    n->ppu_latch = 1;
                } else {
                    n->vram_addr = (uint16_t)((n->vram_addr & 0xFF00) | val);
                    n->ppu_latch = 0;
                }
                break;
            case 7: // $2007 PPUDATA
                nes_ppu_write_mem(n, n->vram_addr, val);
                n->vram_addr = (uint16_t)(n->vram_addr + ((n->ppuctrl & 0x04) ? 32 : 1));
                break;
            default:
                break;
        }
        return;
    }
    if (addr == 0x4000) { n->p1_vol = (uint8_t)(val & 0x0Fu); return; }
    if (addr == 0x4002) { n->p1_timer = (uint16_t)((n->p1_timer & 0x0700u) | val); return; }
    if (addr == 0x4003) { n->p1_timer = (uint16_t)((n->p1_timer & 0x00FFu) | (((uint16_t)(val & 7u)) << 8)); n->p1_len = 12; return; }
    if (addr == 0x4004) { n->p2_vol = (uint8_t)(val & 0x0Fu); return; }
    if (addr == 0x4006) { n->p2_timer = (uint16_t)((n->p2_timer & 0x0700u) | val); return; }
    if (addr == 0x4007) { n->p2_timer = (uint16_t)((n->p2_timer & 0x00FFu) | (((uint16_t)(val & 7u)) << 8)); n->p2_len = 12; return; }
    if (addr == 0x4015) {
        n->apu_en = (uint8_t)(val & 3u);
        if (!(n->apu_en & 1u)) n->p1_len = 0;
        if (!(n->apu_en & 2u)) n->p2_len = 0;
        return;
    }
    if (addr == 0x4014) { // OAM DMA
        uint16_t base = (uint16_t)((uint16_t)val << 8);
        for (int i = 0; i < 256; i++) {
            n->oam[(uint8_t)(n->oamaddr + i)] = nes_cpu_read(n, (uint16_t)(base + i));
        }
        n->cycles += 513;
        return;
    }
    if (addr == 0x4016) {
        n->pad_strobe = (uint8_t)(val & 1);
        if (n->pad_strobe) n->pad_shift = n->pad;
        return;
    }
}

static inline uint16_t nes_read16(nes_t *n, uint16_t addr) {
    uint16_t lo = nes_cpu_read(n, addr);
    uint16_t hi = nes_cpu_read(n, (uint16_t)(addr + 1));
    return (uint16_t)(lo | (hi << 8));
}

static inline void nes_push(nes_t *n, uint8_t v) {
    n->ram[0x0100u + n->sp] = v;
    n->sp--;
}

static inline uint8_t nes_pop(nes_t *n) {
    n->sp++;
    return n->ram[0x0100u + n->sp];
}

static inline void nes_set_zn(nes_t *n, uint8_t v) {
    n->p = (uint8_t)((n->p & ~(NES_F_Z | NES_F_N)) | (v == 0 ? NES_F_Z : 0) | (v & NES_F_N));
}

static inline void nes_set_flag(nes_t *n, uint8_t f, bool on) {
    if (on) n->p |= f;
    else n->p &= (uint8_t)~f;
}

static void nes_adc(nes_t *n, uint8_t v) {
    uint16_t sum = (uint16_t)n->a + (uint16_t)v + (uint16_t)(n->p & NES_F_C);
    uint8_t res = (uint8_t)sum;
    nes_set_flag(n, NES_F_C, sum > 0xFF);
    nes_set_flag(n, NES_F_V, ((~(n->a ^ v)) & (n->a ^ res) & 0x80) != 0);
    n->a = res;
    nes_set_zn(n, n->a);
}

static void nes_cmp(nes_t *n, uint8_t reg, uint8_t v) {
    uint8_t diff = (uint8_t)(reg - v);
    nes_set_flag(n, NES_F_C, reg >= v);
    nes_set_zn(n, diff);
}

static void nes_branch(nes_t *n, bool cond) {
    int8_t off = (int8_t)nes_cpu_read(n, n->pc++);
    if (cond) {
        n->pc = (uint16_t)(n->pc + off);
        n->cycles += 1;
    }
}

// Addressing mode helpers
static inline uint16_t am_imm(nes_t *n)  { return n->pc++; }
static inline uint16_t am_zp(nes_t *n)   { return nes_cpu_read(n, n->pc++); }
static inline uint16_t am_zpx(nes_t *n)  { return (uint8_t)(nes_cpu_read(n, n->pc++) + n->x); }
static inline uint16_t am_zpy(nes_t *n)  { return (uint8_t)(nes_cpu_read(n, n->pc++) + n->y); }
static inline uint16_t am_abs(nes_t *n)  { uint16_t a = nes_read16(n, n->pc); n->pc += 2; return a; }
static inline uint16_t am_absx(nes_t *n) { uint16_t a = nes_read16(n, n->pc); n->pc += 2; return (uint16_t)(a + n->x); }
static inline uint16_t am_absy(nes_t *n) { uint16_t a = nes_read16(n, n->pc); n->pc += 2; return (uint16_t)(a + n->y); }
static inline uint16_t am_indx(nes_t *n) {
    uint8_t zp = (uint8_t)(nes_cpu_read(n, n->pc++) + n->x);
    uint16_t lo = n->ram[zp];
    uint16_t hi = n->ram[(uint8_t)(zp + 1)];
    return (uint16_t)(lo | (hi << 8));
}
static inline uint16_t am_indy(nes_t *n) {
    uint8_t zp = nes_cpu_read(n, n->pc++);
    uint16_t lo = n->ram[zp];
    uint16_t hi = n->ram[(uint8_t)(zp + 1)];
    return (uint16_t)((lo | (hi << 8)) + n->y);
}

void nes_reset(nes_t *n) {
    n->a = 0; n->x = 0; n->y = 0;
    n->sp = 0xFD;
    n->p = NES_F_I | NES_F_U;
    n->pc = nes_read16(n, 0xFFFC);
    n->cycles = 0;
    n->nmi_count = 0;
    n->ppuctrl = 0;
    n->ppumask = 0;
    n->ppustatus = 0;
    n->oamaddr = 0;
    n->scroll_x = 0;
    n->scroll_y = 0;
    n->vram_addr = 0;
    n->ppu_latch = 0;
    n->ppu_read_buf = 0;
    n->pad = 0;
    n->pad_shift = 0;
    n->pad_strobe = 0;
}

static void nes_zero(nes_t *n) {
    for (size_t i = 0; i < sizeof(*n); i++) ((uint8_t *)n)[i] = 0;
}

bool nes_load_ines(nes_t *n, const uint8_t *rom, size_t len) {
    if (!rom || len < 16) return false;
    if (rom[0] != 'N' || rom[1] != 'E' || rom[2] != 'S' || rom[3] != 0x1A) return false;
    uint8_t prg_banks = rom[4];
    uint8_t chr_banks = rom[5];
    uint8_t flags6 = rom[6];
    uint8_t flags7 = rom[7];
    uint8_t mapper = (uint8_t)((flags6 >> 4) | (flags7 & 0xF0));
    if (mapper != 0 || (prg_banks != 1 && prg_banks != 2)) return false;

    size_t off = 16 + ((flags6 & 0x04) ? 512 : 0);
    size_t prg_bytes = (size_t)prg_banks * 16384u;
    size_t chr_bytes = (size_t)chr_banks * 8192u;
    if (len < off + prg_bytes + chr_bytes) return false;

    nes_zero(n);
    n->prg = rom + off;
    n->prg_mask = (prg_banks == 1) ? 0x3FFF : 0x7FFF;
    n->chr = chr_banks ? (rom + off + prg_bytes) : NULL;
    n->mirror_v = (uint8_t)(flags6 & 1);
    n->use_builtin = false;
    n->loaded = true;
    nes_reset(n);
    return true;
}

bool nes_load_builtin(nes_t *n) {
    nes_zero(n);
    n->prg = NULL;
    n->chr = NULL;
    n->prg_mask = 0x3FFF;
    n->mirror_v = 0;
    n->use_builtin = true;
    n->loaded = true;
    nes_reset(n);
    return true;
}

void nes_nmi(nes_t *n) {
    nes_push(n, (uint8_t)(n->pc >> 8));
    nes_push(n, (uint8_t)(n->pc & 0xFF));
    nes_push(n, (uint8_t)((n->p & ~NES_F_B) | NES_F_U));
    n->p |= NES_F_I;
    n->pc = nes_read16(n, 0xFFFA);
    n->cycles += 7;
    n->nmi_count++;
}

int nes_cpu_step(nes_t *n) {
    uint32_t c0 = n->cycles;
    uint8_t op = nes_cpu_read(n, n->pc++);
    uint16_t addr;
    uint8_t v;

    switch (op) {
        // LDA
        case 0xA9: n->a = nes_cpu_read(n, am_imm(n));  nes_set_zn(n, n->a); n->cycles += 2; break;
        case 0xA5: n->a = nes_cpu_read(n, am_zp(n));   nes_set_zn(n, n->a); n->cycles += 3; break;
        case 0xB5: n->a = nes_cpu_read(n, am_zpx(n));  nes_set_zn(n, n->a); n->cycles += 4; break;
        case 0xAD: n->a = nes_cpu_read(n, am_abs(n));  nes_set_zn(n, n->a); n->cycles += 4; break;
        case 0xBD: n->a = nes_cpu_read(n, am_absx(n)); nes_set_zn(n, n->a); n->cycles += 4; break;
        case 0xB9: n->a = nes_cpu_read(n, am_absy(n)); nes_set_zn(n, n->a); n->cycles += 4; break;
        case 0xA1: n->a = nes_cpu_read(n, am_indx(n)); nes_set_zn(n, n->a); n->cycles += 6; break;
        case 0xB1: n->a = nes_cpu_read(n, am_indy(n)); nes_set_zn(n, n->a); n->cycles += 5; break;

        // LDX
        case 0xA2: n->x = nes_cpu_read(n, am_imm(n));  nes_set_zn(n, n->x); n->cycles += 2; break;
        case 0xA6: n->x = nes_cpu_read(n, am_zp(n));   nes_set_zn(n, n->x); n->cycles += 3; break;
        case 0xB6: n->x = nes_cpu_read(n, am_zpy(n));  nes_set_zn(n, n->x); n->cycles += 4; break;
        case 0xAE: n->x = nes_cpu_read(n, am_abs(n));  nes_set_zn(n, n->x); n->cycles += 4; break;
        case 0xBE: n->x = nes_cpu_read(n, am_absy(n)); nes_set_zn(n, n->x); n->cycles += 4; break;

        // LDY
        case 0xA0: n->y = nes_cpu_read(n, am_imm(n));  nes_set_zn(n, n->y); n->cycles += 2; break;
        case 0xA4: n->y = nes_cpu_read(n, am_zp(n));   nes_set_zn(n, n->y); n->cycles += 3; break;
        case 0xB4: n->y = nes_cpu_read(n, am_zpx(n));  nes_set_zn(n, n->y); n->cycles += 4; break;
        case 0xAC: n->y = nes_cpu_read(n, am_abs(n));  nes_set_zn(n, n->y); n->cycles += 4; break;
        case 0xBC: n->y = nes_cpu_read(n, am_absx(n)); nes_set_zn(n, n->y); n->cycles += 4; break;

        // STA
        case 0x85: nes_cpu_write(n, am_zp(n),   n->a); n->cycles += 3; break;
        case 0x95: nes_cpu_write(n, am_zpx(n),  n->a); n->cycles += 4; break;
        case 0x8D: nes_cpu_write(n, am_abs(n),  n->a); n->cycles += 4; break;
        case 0x9D: nes_cpu_write(n, am_absx(n), n->a); n->cycles += 5; break;
        case 0x99: nes_cpu_write(n, am_absy(n), n->a); n->cycles += 5; break;
        case 0x81: nes_cpu_write(n, am_indx(n), n->a); n->cycles += 6; break;
        case 0x91: nes_cpu_write(n, am_indy(n), n->a); n->cycles += 6; break;

        // STX
        case 0x86: nes_cpu_write(n, am_zp(n),  n->x); n->cycles += 3; break;
        case 0x96: nes_cpu_write(n, am_zpy(n), n->x); n->cycles += 4; break;
        case 0x8E: nes_cpu_write(n, am_abs(n), n->x); n->cycles += 4; break;

        // STY
        case 0x84: nes_cpu_write(n, am_zp(n),  n->y); n->cycles += 3; break;
        case 0x94: nes_cpu_write(n, am_zpx(n), n->y); n->cycles += 4; break;
        case 0x8C: nes_cpu_write(n, am_abs(n), n->y); n->cycles += 4; break;

        // Transfers
        case 0xAA: n->x = n->a;  nes_set_zn(n, n->x); n->cycles += 2; break; // TAX
        case 0x8A: n->a = n->x;  nes_set_zn(n, n->a); n->cycles += 2; break; // TXA
        case 0xA8: n->y = n->a;  nes_set_zn(n, n->y); n->cycles += 2; break; // TAY
        case 0x98: n->a = n->y;  nes_set_zn(n, n->a); n->cycles += 2; break; // TYA
        case 0xBA: n->x = n->sp; nes_set_zn(n, n->x); n->cycles += 2; break; // TSX
        case 0x9A: n->sp = n->x; n->cycles += 2; break;                      // TXS

        // ADC
        case 0x69: nes_adc(n, nes_cpu_read(n, am_imm(n)));  n->cycles += 2; break;
        case 0x65: nes_adc(n, nes_cpu_read(n, am_zp(n)));   n->cycles += 3; break;
        case 0x75: nes_adc(n, nes_cpu_read(n, am_zpx(n)));  n->cycles += 4; break;
        case 0x6D: nes_adc(n, nes_cpu_read(n, am_abs(n)));  n->cycles += 4; break;
        case 0x7D: nes_adc(n, nes_cpu_read(n, am_absx(n))); n->cycles += 4; break;
        case 0x79: nes_adc(n, nes_cpu_read(n, am_absy(n))); n->cycles += 4; break;
        case 0x61: nes_adc(n, nes_cpu_read(n, am_indx(n))); n->cycles += 6; break;
        case 0x71: nes_adc(n, nes_cpu_read(n, am_indy(n))); n->cycles += 5; break;

        // SBC
        case 0xE9: nes_adc(n, (uint8_t)(nes_cpu_read(n, am_imm(n))  ^ 0xFF)); n->cycles += 2; break;
        case 0xE5: nes_adc(n, (uint8_t)(nes_cpu_read(n, am_zp(n))   ^ 0xFF)); n->cycles += 3; break;
        case 0xF5: nes_adc(n, (uint8_t)(nes_cpu_read(n, am_zpx(n))  ^ 0xFF)); n->cycles += 4; break;
        case 0xED: nes_adc(n, (uint8_t)(nes_cpu_read(n, am_abs(n))  ^ 0xFF)); n->cycles += 4; break;
        case 0xFD: nes_adc(n, (uint8_t)(nes_cpu_read(n, am_absx(n)) ^ 0xFF)); n->cycles += 4; break;
        case 0xF9: nes_adc(n, (uint8_t)(nes_cpu_read(n, am_absy(n)) ^ 0xFF)); n->cycles += 4; break;
        case 0xE1: nes_adc(n, (uint8_t)(nes_cpu_read(n, am_indx(n)) ^ 0xFF)); n->cycles += 6; break;
        case 0xF1: nes_adc(n, (uint8_t)(nes_cpu_read(n, am_indy(n)) ^ 0xFF)); n->cycles += 5; break;

        // INC / DEC
        case 0xE6: addr = am_zp(n);   v = (uint8_t)(nes_cpu_read(n, addr) + 1); nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 5; break;
        case 0xF6: addr = am_zpx(n);  v = (uint8_t)(nes_cpu_read(n, addr) + 1); nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 6; break;
        case 0xEE: addr = am_abs(n);  v = (uint8_t)(nes_cpu_read(n, addr) + 1); nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 6; break;
        case 0xFE: addr = am_absx(n); v = (uint8_t)(nes_cpu_read(n, addr) + 1); nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 7; break;

        case 0xC6: addr = am_zp(n);   v = (uint8_t)(nes_cpu_read(n, addr) - 1); nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 5; break;
        case 0xD6: addr = am_zpx(n);  v = (uint8_t)(nes_cpu_read(n, addr) - 1); nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 6; break;
        case 0xCE: addr = am_abs(n);  v = (uint8_t)(nes_cpu_read(n, addr) - 1); nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 6; break;
        case 0xDE: addr = am_absx(n); v = (uint8_t)(nes_cpu_read(n, addr) - 1); nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 7; break;

        case 0xE8: n->x++; nes_set_zn(n, n->x); n->cycles += 2; break; // INX
        case 0xCA: n->x--; nes_set_zn(n, n->x); n->cycles += 2; break; // DEX
        case 0xC8: n->y++; nes_set_zn(n, n->y); n->cycles += 2; break; // INY
        case 0x88: n->y--; nes_set_zn(n, n->y); n->cycles += 2; break; // DEY

        // AND
        case 0x29: n->a &= nes_cpu_read(n, am_imm(n));  nes_set_zn(n, n->a); n->cycles += 2; break;
        case 0x25: n->a &= nes_cpu_read(n, am_zp(n));   nes_set_zn(n, n->a); n->cycles += 3; break;
        case 0x35: n->a &= nes_cpu_read(n, am_zpx(n));  nes_set_zn(n, n->a); n->cycles += 4; break;
        case 0x2D: n->a &= nes_cpu_read(n, am_abs(n));  nes_set_zn(n, n->a); n->cycles += 4; break;
        case 0x3D: n->a &= nes_cpu_read(n, am_absx(n)); nes_set_zn(n, n->a); n->cycles += 4; break;
        case 0x39: n->a &= nes_cpu_read(n, am_absy(n)); nes_set_zn(n, n->a); n->cycles += 4; break;
        case 0x21: n->a &= nes_cpu_read(n, am_indx(n)); nes_set_zn(n, n->a); n->cycles += 6; break;
        case 0x31: n->a &= nes_cpu_read(n, am_indy(n)); nes_set_zn(n, n->a); n->cycles += 5; break;

        // ORA
        case 0x09: n->a |= nes_cpu_read(n, am_imm(n));  nes_set_zn(n, n->a); n->cycles += 2; break;
        case 0x05: n->a |= nes_cpu_read(n, am_zp(n));   nes_set_zn(n, n->a); n->cycles += 3; break;
        case 0x15: n->a |= nes_cpu_read(n, am_zpx(n));  nes_set_zn(n, n->a); n->cycles += 4; break;
        case 0x0D: n->a |= nes_cpu_read(n, am_abs(n));  nes_set_zn(n, n->a); n->cycles += 4; break;
        case 0x1D: n->a |= nes_cpu_read(n, am_absx(n)); nes_set_zn(n, n->a); n->cycles += 4; break;
        case 0x19: n->a |= nes_cpu_read(n, am_absy(n)); nes_set_zn(n, n->a); n->cycles += 4; break;
        case 0x01: n->a |= nes_cpu_read(n, am_indx(n)); nes_set_zn(n, n->a); n->cycles += 6; break;
        case 0x11: n->a |= nes_cpu_read(n, am_indy(n)); nes_set_zn(n, n->a); n->cycles += 5; break;

        // EOR
        case 0x49: n->a ^= nes_cpu_read(n, am_imm(n));  nes_set_zn(n, n->a); n->cycles += 2; break;
        case 0x45: n->a ^= nes_cpu_read(n, am_zp(n));   nes_set_zn(n, n->a); n->cycles += 3; break;
        case 0x55: n->a ^= nes_cpu_read(n, am_zpx(n));  nes_set_zn(n, n->a); n->cycles += 4; break;
        case 0x4D: n->a ^= nes_cpu_read(n, am_abs(n));  nes_set_zn(n, n->a); n->cycles += 4; break;
        case 0x5D: n->a ^= nes_cpu_read(n, am_absx(n)); nes_set_zn(n, n->a); n->cycles += 4; break;
        case 0x59: n->a ^= nes_cpu_read(n, am_absy(n)); nes_set_zn(n, n->a); n->cycles += 4; break;
        case 0x41: n->a ^= nes_cpu_read(n, am_indx(n)); nes_set_zn(n, n->a); n->cycles += 6; break;
        case 0x51: n->a ^= nes_cpu_read(n, am_indy(n)); nes_set_zn(n, n->a); n->cycles += 5; break;

        // ASL
        case 0x0A: nes_set_flag(n, NES_F_C, (n->a & 0x80) != 0); n->a <<= 1; nes_set_zn(n, n->a); n->cycles += 2; break;
        case 0x06: addr = am_zp(n);   v = nes_cpu_read(n, addr); nes_set_flag(n, NES_F_C, (v & 0x80) != 0); v <<= 1; nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 5; break;
        case 0x16: addr = am_zpx(n);  v = nes_cpu_read(n, addr); nes_set_flag(n, NES_F_C, (v & 0x80) != 0); v <<= 1; nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 6; break;
        case 0x0E: addr = am_abs(n);  v = nes_cpu_read(n, addr); nes_set_flag(n, NES_F_C, (v & 0x80) != 0); v <<= 1; nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 6; break;
        case 0x1E: addr = am_absx(n); v = nes_cpu_read(n, addr); nes_set_flag(n, NES_F_C, (v & 0x80) != 0); v <<= 1; nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 7; break;

        // LSR
        case 0x4A: nes_set_flag(n, NES_F_C, (n->a & 0x01) != 0); n->a >>= 1; nes_set_zn(n, n->a); n->cycles += 2; break;
        case 0x46: addr = am_zp(n);   v = nes_cpu_read(n, addr); nes_set_flag(n, NES_F_C, (v & 0x01) != 0); v >>= 1; nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 5; break;
        case 0x56: addr = am_zpx(n);  v = nes_cpu_read(n, addr); nes_set_flag(n, NES_F_C, (v & 0x01) != 0); v >>= 1; nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 6; break;
        case 0x4E: addr = am_abs(n);  v = nes_cpu_read(n, addr); nes_set_flag(n, NES_F_C, (v & 0x01) != 0); v >>= 1; nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 6; break;
        case 0x5E: addr = am_absx(n); v = nes_cpu_read(n, addr); nes_set_flag(n, NES_F_C, (v & 0x01) != 0); v >>= 1; nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 7; break;

        // ROL
        case 0x2A: { uint8_t c = n->p & NES_F_C; nes_set_flag(n, NES_F_C, (n->a & 0x80) != 0); n->a = (uint8_t)((n->a << 1) | c); nes_set_zn(n, n->a); n->cycles += 2; break; }
        case 0x26: { addr = am_zp(n);   v = nes_cpu_read(n, addr); uint8_t c = n->p & NES_F_C; nes_set_flag(n, NES_F_C, (v & 0x80) != 0); v = (uint8_t)((v << 1) | c); nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 5; break; }
        case 0x36: { addr = am_zpx(n);  v = nes_cpu_read(n, addr); uint8_t c = n->p & NES_F_C; nes_set_flag(n, NES_F_C, (v & 0x80) != 0); v = (uint8_t)((v << 1) | c); nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 6; break; }
        case 0x2E: { addr = am_abs(n);  v = nes_cpu_read(n, addr); uint8_t c = n->p & NES_F_C; nes_set_flag(n, NES_F_C, (v & 0x80) != 0); v = (uint8_t)((v << 1) | c); nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 6; break; }
        case 0x3E: { addr = am_absx(n); v = nes_cpu_read(n, addr); uint8_t c = n->p & NES_F_C; nes_set_flag(n, NES_F_C, (v & 0x80) != 0); v = (uint8_t)((v << 1) | c); nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 7; break; }

        // ROR
        case 0x6A: { uint8_t c = (uint8_t)((n->p & NES_F_C) << 7); nes_set_flag(n, NES_F_C, (n->a & 0x01) != 0); n->a = (uint8_t)((n->a >> 1) | c); nes_set_zn(n, n->a); n->cycles += 2; break; }
        case 0x66: { addr = am_zp(n);   v = nes_cpu_read(n, addr); uint8_t c = (uint8_t)((n->p & NES_F_C) << 7); nes_set_flag(n, NES_F_C, (v & 0x01) != 0); v = (uint8_t)((v >> 1) | c); nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 5; break; }
        case 0x76: { addr = am_zpx(n);  v = nes_cpu_read(n, addr); uint8_t c = (uint8_t)((n->p & NES_F_C) << 7); nes_set_flag(n, NES_F_C, (v & 0x01) != 0); v = (uint8_t)((v >> 1) | c); nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 6; break; }
        case 0x6E: { addr = am_abs(n);  v = nes_cpu_read(n, addr); uint8_t c = (uint8_t)((n->p & NES_F_C) << 7); nes_set_flag(n, NES_F_C, (v & 0x01) != 0); v = (uint8_t)((v >> 1) | c); nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 6; break; }
        case 0x7E: { addr = am_absx(n); v = nes_cpu_read(n, addr); uint8_t c = (uint8_t)((n->p & NES_F_C) << 7); nes_set_flag(n, NES_F_C, (v & 0x01) != 0); v = (uint8_t)((v >> 1) | c); nes_cpu_write(n, addr, v); nes_set_zn(n, v); n->cycles += 7; break; }

        // BIT
        case 0x24: v = nes_cpu_read(n, am_zp(n));  nes_set_flag(n, NES_F_Z, (n->a & v) == 0); nes_set_flag(n, NES_F_N, (v & 0x80) != 0); nes_set_flag(n, NES_F_V, (v & 0x40) != 0); n->cycles += 3; break;
        case 0x2C: v = nes_cpu_read(n, am_abs(n)); nes_set_flag(n, NES_F_Z, (n->a & v) == 0); nes_set_flag(n, NES_F_N, (v & 0x80) != 0); nes_set_flag(n, NES_F_V, (v & 0x40) != 0); n->cycles += 4; break;

        // CMP / CPX / CPY
        case 0xC9: nes_cmp(n, n->a, nes_cpu_read(n, am_imm(n)));  n->cycles += 2; break;
        case 0xC5: nes_cmp(n, n->a, nes_cpu_read(n, am_zp(n)));   n->cycles += 3; break;
        case 0xD5: nes_cmp(n, n->a, nes_cpu_read(n, am_zpx(n)));  n->cycles += 4; break;
        case 0xCD: nes_cmp(n, n->a, nes_cpu_read(n, am_abs(n)));  n->cycles += 4; break;
        case 0xDD: nes_cmp(n, n->a, nes_cpu_read(n, am_absx(n))); n->cycles += 4; break;
        case 0xD9: nes_cmp(n, n->a, nes_cpu_read(n, am_absy(n))); n->cycles += 4; break;
        case 0xC1: nes_cmp(n, n->a, nes_cpu_read(n, am_indx(n))); n->cycles += 6; break;
        case 0xD1: nes_cmp(n, n->a, nes_cpu_read(n, am_indy(n))); n->cycles += 5; break;

        case 0xE0: nes_cmp(n, n->x, nes_cpu_read(n, am_imm(n)));  n->cycles += 2; break;
        case 0xE4: nes_cmp(n, n->x, nes_cpu_read(n, am_zp(n)));   n->cycles += 3; break;
        case 0xEC: nes_cmp(n, n->x, nes_cpu_read(n, am_abs(n)));  n->cycles += 4; break;

        case 0xC0: nes_cmp(n, n->y, nes_cpu_read(n, am_imm(n)));  n->cycles += 2; break;
        case 0xC4: nes_cmp(n, n->y, nes_cpu_read(n, am_zp(n)));   n->cycles += 3; break;
        case 0xCC: nes_cmp(n, n->y, nes_cpu_read(n, am_abs(n)));  n->cycles += 4; break;

        // Branches
        case 0x10: nes_branch(n, (n->p & NES_F_N) == 0); n->cycles += 2; break; // BPL
        case 0x30: nes_branch(n, (n->p & NES_F_N) != 0); n->cycles += 2; break; // BMI
        case 0x50: nes_branch(n, (n->p & NES_F_V) == 0); n->cycles += 2; break; // BVC
        case 0x70: nes_branch(n, (n->p & NES_F_V) != 0); n->cycles += 2; break; // BVS
        case 0x90: nes_branch(n, (n->p & NES_F_C) == 0); n->cycles += 2; break; // BCC
        case 0xB0: nes_branch(n, (n->p & NES_F_C) != 0); n->cycles += 2; break; // BCS
        case 0xD0: nes_branch(n, (n->p & NES_F_Z) == 0); n->cycles += 2; break; // BNE
        case 0xF0: nes_branch(n, (n->p & NES_F_Z) != 0); n->cycles += 2; break; // BEQ

        // Jumps & Subroutines
        case 0x4C: n->pc = am_abs(n); n->cycles += 3; break; // JMP abs
        case 0x6C: { // JMP ind (with 6502 page-boundary wrap)
            uint16_t ptr = am_abs(n);
            uint16_t lo = nes_cpu_read(n, ptr);
            uint16_t hi = nes_cpu_read(n, (uint16_t)((ptr & 0xFF00) | ((ptr + 1) & 0x00FF)));
            n->pc = (uint16_t)(lo | (hi << 8));
            n->cycles += 5;
            break;
        }
        case 0x20: { // JSR
            uint16_t target = am_abs(n);
            uint16_t ret = (uint16_t)(n->pc - 1);
            nes_push(n, (uint8_t)(ret >> 8));
            nes_push(n, (uint8_t)(ret & 0xFF));
            n->pc = target;
            n->cycles += 6;
            break;
        }
        case 0x60: { // RTS
            uint16_t lo = nes_pop(n);
            uint16_t hi = nes_pop(n);
            n->pc = (uint16_t)((lo | (hi << 8)) + 1);
            n->cycles += 6;
            break;
        }
        case 0x40: { // RTI
            n->p = (uint8_t)((nes_pop(n) & ~NES_F_B) | NES_F_U);
            uint16_t lo = nes_pop(n);
            uint16_t hi = nes_pop(n);
            n->pc = (uint16_t)(lo | (hi << 8));
            n->cycles += 6;
            break;
        }
        case 0x00: { // BRK
            n->pc++;
            nes_push(n, (uint8_t)(n->pc >> 8));
            nes_push(n, (uint8_t)(n->pc & 0xFF));
            nes_push(n, (uint8_t)(n->p | NES_F_B | NES_F_U));
            n->p |= NES_F_I;
            n->pc = nes_read16(n, 0xFFFE);
            n->cycles += 7;
            break;
        }

        // Flags
        case 0x18: nes_set_flag(n, NES_F_C, false); n->cycles += 2; break; // CLC
        case 0x38: nes_set_flag(n, NES_F_C, true);  n->cycles += 2; break; // SEC
        case 0x58: nes_set_flag(n, NES_F_I, false); n->cycles += 2; break; // CLI
        case 0x78: nes_set_flag(n, NES_F_I, true);  n->cycles += 2; break; // SEI
        case 0xB8: nes_set_flag(n, NES_F_V, false); n->cycles += 2; break; // CLV
        case 0xD8: nes_set_flag(n, NES_F_D, false); n->cycles += 2; break; // CLD
        case 0xF8: nes_set_flag(n, NES_F_D, true);  n->cycles += 2; break; // SED

        // Stack
        case 0x48: nes_push(n, n->a); n->cycles += 3; break; // PHA
        case 0x68: n->a = nes_pop(n); nes_set_zn(n, n->a); n->cycles += 4; break; // PLA
        case 0x08: nes_push(n, (uint8_t)(n->p | NES_F_B | NES_F_U)); n->cycles += 3; break; // PHP
        case 0x28: n->p = (uint8_t)((nes_pop(n) & ~NES_F_B) | NES_F_U); n->cycles += 4; break; // PLP

        // NOP & unimplemented fallback
        case 0xEA:
        default:
            n->cycles += 2;
            break;
    }

    return (int)(n->cycles - c0);
}

__attribute__((optimize("O2")))
void nes_frame(nes_t *n, uint8_t pad) {
    if (!n->loaded) return;
    n->pad = pad;
    if (n->pad_strobe) n->pad_shift = pad;

    // Visible frame (~27,507 NTSC CPU cycles) + Sprite 0 Hit ($2002 bit 6)
    n->ppustatus &= (uint8_t)~0xC0u;
    bool can_s0 = ((n->ppumask & 0x18u) == 0x18u) && (n->oam[0] < 239u);
    n->split_y = can_s0 ? (uint8_t)(n->oam[0] + 8u) : 0u;
    n->top_scroll_x = n->scroll_x;
    n->top_nt = (uint8_t)(n->ppuctrl & 3u);
    uint32_t s0_cyc = n->cycles + (uint32_t)(n->oam[0] + 1u) * 114u;
    bool s0_done = false;
    uint32_t target = n->cycles + 27507u;
    while ((int32_t)(target - n->cycles) > 0) {
        nes_cpu_step(n);
        if (can_s0 && !s0_done && (int32_t)(n->cycles - s0_cyc) >= 0) {
            n->ppustatus |= 0x40u;
            s0_done = true;
        }
    }

    // VBlank NMI'si HUD için scroll'u 0'a ezmeden önce oyun dünyasının gerçek scroll'unu yakala!
    n->world_scroll_x = n->scroll_x;
    n->world_scroll_y = n->scroll_y;
    n->world_nt = (uint8_t)(n->ppuctrl & 3u);

    // VBlank (~2,273 NTSC CPU cycles)
    n->ppustatus |= 0x80u;
    if (n->ppuctrl & 0x80u) {
        nes_nmi(n);
    }
    target = n->cycles + 2273u;
    while ((int32_t)(target - n->cycles) > 0) {
        nes_cpu_step(n);
    }

    // 1-bit PWM Buzzer için aktif Pulse kanal frekansını hesapla
    uint16_t hz = 0;
    if ((n->apu_en & 1u) && n->p1_len > 0 && n->p1_vol > 0 && n->p1_timer >= 8u && n->p1_timer < 2000u) {
        hz = (uint16_t)(111861u / (uint32_t)(n->p1_timer + 1u));
    } else if ((n->apu_en & 2u) && n->p2_len > 0 && n->p2_vol > 0 && n->p2_timer >= 8u && n->p2_timer < 2000u) {
        hz = (uint16_t)(111861u / (uint32_t)(n->p2_timer + 1u));
    }
    if (n->p1_len > 0) n->p1_len--;
    if (n->p2_len > 0) n->p2_len--;
    n->audio_hz = hz;
}

__attribute__((optimize("O2")))
void nes_draw(const nes_t *n, band_t *b) {
    uint16_t backdrop = nes_pal565[n->pal[0] & 0x3F];
    bool show_bg = (n->ppumask & 0x08) != 0;
    bool show_sp = (n->ppumask & 0x10) != 0;
    uint16_t bg_pat = (n->ppuctrl & 0x10) ? 0x1000 : 0x0000;
    uint16_t sp_pat = (n->ppuctrl & 0x08) ? 0x1000 : 0x0000;

    for (int ry = 0; ry < b->h; ry++) {
        int y = b->y0 + ry;
        uint16_t *row = b->px + ry * LCD_W;

        // Left & right dark borders (32 px each) with subtle 1px bezel
        for (int x = 0; x < NES_X_OFF - 1; x++) row[x] = 0x0841;
        row[NES_X_OFF - 1] = 0x2945;
        row[NES_X_OFF + NES_SCREEN_W] = 0x2945;
        for (int x = NES_X_OFF + NES_SCREEN_W + 1; x < LCD_W; x++) row[x] = 0x0841;

        if (y < 0 || y >= NES_SCREEN_H) {
            for (int x = 0; x < NES_SCREEN_W; x++) row[NES_X_OFF + x] = 0x0000;
            continue;
        }

        // Background scanline (track opacity in bg_opaque[] for sprite priority)
        uint8_t bg_pix[NES_SCREEN_W];
        if (!show_bg) {
            for (int x = 0; x < NES_SCREEN_W; x++) {
                row[NES_X_OFF + x] = backdrop;
                bg_pix[x] = 0;
            }
        } else {
            bool in_top = (n->split_y > 0 && y < (int)n->split_y);
            uint8_t cur_sx = in_top ? n->top_scroll_x : n->world_scroll_x;
            uint8_t cur_sy = in_top ? 0u : n->world_scroll_y;
            uint8_t cur_nt = in_top ? n->top_nt : n->world_nt;
            int wy = y + cur_sy;
            uint8_t nt_y = (uint8_t)((cur_nt >> 1) & 1);
            if (wy >= 240) { wy -= 240; nt_y ^= 1; }
            int tile_y = wy >> 3;
            int fine_y = wy & 7;

            int x = 0;
            while (x < NES_SCREEN_W) {
                int wx = x + cur_sx;
                uint8_t nt_x = (uint8_t)(cur_nt & 1);
                if (wx >= 256) { wx -= 256; nt_x ^= 1; }
                int tile_x = wx >> 3;
                int fine_x = wx & 7;

                uint16_t nt_base = (uint16_t)(0x2000u + (((uint16_t)nt_y << 1) | nt_x) * 0x0400u);
                uint8_t tile = n->vram[nes_nt_mirror(n, (uint16_t)(nt_base + tile_y * 32 + tile_x))];
                uint16_t pat_addr = (uint16_t)(bg_pat + ((uint16_t)tile << 4) + fine_y);
                uint8_t p0 = nes_chr_read(n, pat_addr);
                uint8_t p1 = nes_chr_read(n, (uint16_t)(pat_addr + 8));

                uint16_t attr_addr = (uint16_t)(nt_base + 0x03C0u + (tile_y >> 2) * 8 + (tile_x >> 2));
                uint8_t attr = n->vram[nes_nt_mirror(n, attr_addr)];
                uint8_t pal_off = (uint8_t)(((attr >> (((tile_y & 2) << 1) | (tile_x & 2))) & 3) << 2);
                uint16_t c1 = nes_pal565[n->pal[pal_off | 1] & 0x3F];
                uint16_t c2 = nes_pal565[n->pal[pal_off | 2] & 0x3F];
                uint16_t c3 = nes_pal565[n->pal[pal_off | 3] & 0x3F];

                int run = 8 - fine_x;
                if (x + run > NES_SCREEN_W) run = NES_SCREEN_W - x;
                for (int k = 0; k < run; k++, x++) {
                    uint8_t bit = (uint8_t)(7 - (fine_x + k));
                    uint8_t ci = (uint8_t)(((p0 >> bit) & 1) | (((p1 >> bit) & 1) << 1));
                    bg_pix[x] = ci;
                    row[NES_X_OFF + x] = (ci == 0) ? backdrop : (ci == 1) ? c1 : (ci == 2) ? c2 : c3;
                }
            }
        }

        // OAM 8x8 sprites (back-to-front: 63 down to 0 so sprite 0 has top priority)
        if (show_sp) {
            for (int i = 63; i >= 0; i--) {
                int sy = (int)n->oam[i * 4 + 0] + 1;
                if (y < sy || y >= sy + 8) continue;
                uint8_t tile = n->oam[i * 4 + 1];
                uint8_t attr = n->oam[i * 4 + 2];
                int sx = (int)n->oam[i * 4 + 3];

                int fy = y - sy;
                if (attr & 0x80) fy = 7 - fy;
                uint16_t pat_addr = (uint16_t)(sp_pat + ((uint16_t)tile << 4) + fy);
                uint8_t p0 = nes_chr_read(n, pat_addr);
                uint8_t p1 = nes_chr_read(n, (uint16_t)(pat_addr + 8));
                uint8_t pal_base = (uint8_t)(16 + ((attr & 3) << 2));
                bool behind = (attr & 0x20) != 0;

                for (int fx = 0; fx < 8; fx++) {
                    int px = sx + fx;
                    if (px < 0 || px >= NES_SCREEN_W) continue;
                    uint8_t bit = (attr & 0x40) ? (uint8_t)fx : (uint8_t)(7 - fx);
                    uint8_t ci = (uint8_t)(((p0 >> bit) & 1) | (((p1 >> bit) & 1) << 1));
                    if (ci == 0) continue;
                    if (behind && bg_pix[px] != 0) continue;
                    row[NES_X_OFF + px] = nes_pal565[n->pal[pal_base | ci] & 0x3F];
                }
            }
        }
    }
}
