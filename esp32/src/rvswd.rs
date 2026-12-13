//! Built-in CH32V303 2-wire RVSWD hardware debugger & Flash programmer over GPIO0/GPIO1.
//! Allows 100% wireless recovery & flashing of DMT-99 even if app.bin or boot.bin is bricked.

use embedded_storage::ReadStorage;
use esp_hal::time::Instant;
use esp_storage::FlashStorage;

// ESP32-C3 GPIO & IO_MUX register addresses (TRM Ch. 5)
const GPIO_OUT_W1TS: *mut u32 = 0x6000_4008 as *mut u32;
const GPIO_OUT_W1TC: *mut u32 = 0x6000_400C as *mut u32;
const GPIO_ENABLE_W1TS: *mut u32 = 0x6000_4024 as *mut u32;
const GPIO_ENABLE_W1TC: *mut u32 = 0x6000_4028 as *mut u32;
const GPIO_IN: *const u32 = 0x6000_403C as *const u32;
const GPIO_PIN_BASE: usize = 0x6000_4074;
const GPIO_FUNC_OUT_BASE: usize = 0x6000_4554;
const IO_MUX_GPIO_BASE: usize = 0x6000_9004;

const BIT_US: u64 = 5; // ~100 kHz RVSWD clock (proven safe with internal 45k pull-up)

#[inline(always)]
fn delay_us(us: u64) {
    let t0 = Instant::now();
    while t0.elapsed().as_micros() < us {}
}

pub struct Rvswd {
    pub dio: u8,
    pub clk: u8,
}

impl Rvswd {
    pub fn new(dio: u8, clk: u8) -> Self {
        let s = Self { dio, clk };
        s.init_pins();
        s
    }

    fn init_pins(&self) {
        unsafe {
            for pin in [self.dio, self.clk] {
                // IO_MUX: MCU_SEL=1 (GPIO), FUN_IE=1 (input en), FUN_WPU=1 (pull-up), FUN_DRV=2
                let mux = (IO_MUX_GPIO_BASE + (pin as usize) * 4) as *mut u32;
                mux.write_volatile((1 << 12) | (2 << 10) | (1 << 9) | (1 << 8));
                // Route simple GPIO output (0x80) to pad (detaches UART1)
                let out_sel = (GPIO_FUNC_OUT_BASE + (pin as usize) * 4) as *mut u32;
                out_sel.write_volatile(0x80);
                // Push-pull pad driver
                let pcfg = (GPIO_PIN_BASE + (pin as usize) * 4) as *mut u32;
                pcfg.write_volatile(0);
            }
            // Idle HIGH, both outputs enabled initially
            GPIO_OUT_W1TS.write_volatile((1u32 << self.dio) | (1u32 << self.clk));
            GPIO_ENABLE_W1TS.write_volatile((1u32 << self.dio) | (1u32 << self.clk));
        }
        delay_us(20);
    }

    #[inline(always)]
    fn clk_set(&self, hi: bool) {
        unsafe {
            if hi {
                GPIO_OUT_W1TS.write_volatile(1u32 << self.clk);
            } else {
                GPIO_OUT_W1TC.write_volatile(1u32 << self.clk);
            }
        }
    }

    #[inline(always)]
    fn dio_out(&self, hi: bool) {
        unsafe {
            if hi {
                GPIO_OUT_W1TS.write_volatile(1u32 << self.dio);
            } else {
                GPIO_OUT_W1TC.write_volatile(1u32 << self.dio);
            }
            GPIO_ENABLE_W1TS.write_volatile(1u32 << self.dio);
        }
    }

    #[inline(always)]
    fn dio_release(&self) {
        unsafe {
            GPIO_ENABLE_W1TC.write_volatile(1u32 << self.dio);
        }
    }

    #[inline(always)]
    fn dio_get(&self) -> bool {
        unsafe { ((GPIO_IN.read_volatile() >> self.dio) & 1) != 0 }
    }

    fn start(&self) {
        self.dio_out(true);
        self.clk_set(true);
        delay_us(BIT_US);
        self.dio_out(false);
        delay_us(BIT_US);
        self.clk_set(false);
        delay_us(BIT_US);
    }

    fn stop(&self) {
        self.dio_out(false);
        delay_us(BIT_US);
        self.dio_out(true);
        delay_us(BIT_US);
    }

    fn wbit(&self, v: bool) {
        self.clk_set(false);
        self.dio_out(v);
        delay_us(BIT_US);
        self.clk_set(true);
        delay_us(BIT_US);
    }

    fn rbit(&self) -> bool {
        self.clk_set(false);
        self.dio_release();
        delay_us(BIT_US);
        self.clk_set(true);
        delay_us(BIT_US);
        self.dio_get()
    }

    pub fn line_reset(&self) {
        self.dio_out(true);
        self.clk_set(true);
        delay_us(BIT_US);
        for _ in 0..300 {
            self.clk_set(false);
            delay_us(3);
            self.clk_set(true);
            delay_us(3);
        }
        self.stop();
    }

    pub fn write_reg(&self, reg: u8, val: u32) {
        self.start();
        let mut p = false;
        for b in (0..7).rev() {
            let bit = ((reg >> b) & 1) != 0;
            self.wbit(bit);
            if bit {
                p = !p;
            }
        }
        self.wbit(true);
        p = !p;
        self.wbit(p);

        // Turnaround 0b10101
        for bit in [true, false, true, false, true] {
            self.wbit(bit);
        }

        p = false;
        for b in (0..32).rev() {
            let bit = ((val >> b) & 1) != 0;
            self.wbit(bit);
            if bit {
                p = !p;
            }
        }
        self.wbit(p);

        // Trailer 0b10111
        for bit in [true, false, true, true, true] {
            self.wbit(bit);
        }
        self.stop();
    }

    pub fn read_reg(&self, reg: u8) -> Result<u32, ()> {
        self.start();
        let mut p = false;
        for b in (0..7).rev() {
            let bit = ((reg >> b) & 1) != 0;
            self.wbit(bit);
            if bit {
                p = !p;
            }
        }
        self.wbit(false);
        self.wbit(p);

        // Turnaround 0b10101
        for bit in [true, false, true, false, true] {
            self.wbit(bit);
        }

        let mut w = 0u32;
        p = false;
        for _ in 0..32 {
            let bit = self.rbit();
            w = (w << 1) | (bit as u32);
            if bit {
                p = !p;
            }
        }
        let pr = self.rbit();

        // Trailer 0b10111
        for bit in [true, false, true, true, true] {
            self.wbit(bit);
        }
        self.stop();
        if p == pr { Ok(w) } else { Err(()) }
    }

    fn clear_err(&self) {
        self.write_reg(0x16, 0x0000_0700);
    }

    fn wait_abs(&self) -> u32 {
        let mut ab = 0u32;
        for _ in 0..50 {
            if let Ok(v) = self.read_reg(0x16) {
                ab = v;
                if ((ab >> 12) & 1) == 0 {
                    break;
                }
            }
        }
        let err = (ab >> 8) & 7;
        if err != 0 {
            self.clear_err();
        }
        err
    }

    pub fn halt(&self) -> Result<u32, ()> {
        self.line_reset();
        self.write_reg(0x10, 0x8000_0001);
        self.write_reg(0x10, 0x8000_0001);
        for _ in 0..30 {
            if let Ok(st) = self.read_reg(0x11) {
                if (st & 0xFF00_030F) == 0x0000_0302 {
                    self.write_reg(0x10, 0x0000_0001);
                    self.clear_err();
                    return Ok(st);
                }
            }
            delay_us(2000);
        }
        Err(())
    }

    fn wreg(&self, r: u16, v: u32) -> u32 {
        self.write_reg(0x04, v);
        self.write_reg(0x17, (r as u32) | (1 << 16) | (1 << 17) | (2 << 20));
        self.wait_abs()
    }

    fn rreg(&self, r: u16) -> u32 {
        self.write_reg(0x17, (r as u32) | (1 << 17) | (2 << 20));
        let _ = self.wait_abs();
        self.read_reg(0x04).unwrap_or(0xFFFF_FFFF)
    }

    fn run_prog(&self, words: &[u32]) -> u32 {
        for i in 0..8usize {
            let w = if i < words.len() { words[i] } else { 0x0010_0073 };
            self.write_reg(0x20 + i as u8, w);
        }
        self.write_reg(0x17, (1 << 18) | (2 << 20));
        self.wait_abs()
    }

    pub fn rmem(&self, addr: u32) -> u32 {
        self.wreg(0x100B, addr);
        let _ = self.run_prog(&[0x9002_4188]); // c.lw a0,0(a1); c.ebreak
        self.rreg(0x100A)
    }

    pub fn wmem(&self, addr: u32, val: u32) -> u32 {
        self.wreg(0x100A, val);
        self.wreg(0x100B, addr);
        self.run_prog(&[0x9002_C188]) // c.sw a0,0(a1); c.ebreak
    }

    pub fn latch_power(&self) {
        self.wmem(0xE004_2004, 1 << 8); // DBG_IWDG_STOP
        self.wmem(0x4000_3000, 0xAAAA); // feed IWDG
        let apb2 = self.rmem(0x4002_1018);
        self.wmem(0x4002_1018, apb2 | (1 << 4)); // IOPCEN
        self.wmem(0x4001_1010, 1 << 1); // PC1 HIGH
        let cfg = self.rmem(0x4001_1000);
        self.wmem(0x4001_1000, (cfg & !(0xF << 4)) | (0x3 << 4)); // PC1 50MHz PP
        self.wmem(0x4001_1010, 1 << 1); // PC1 HIGH
    }

    pub fn unlock_flash(&self) {
        for (reg, key) in [
            (0x4002_2004, 0x4567_0123),
            (0x4002_2004, 0xCDEF_89AB),
            (0x4002_2008, 0x4567_0123),
            (0x4002_2008, 0xCDEF_89AB),
            (0x4002_2024, 0x4567_0123),
            (0x4002_2024, 0xCDEF_89AB),
        ] {
            self.wmem(reg, key);
        }
    }

    fn wait_flash(&self, mask: u32, max_ms: u32) -> bool {
        for _ in 0..(max_ms * 10) {
            if (self.rmem(0x4002_200C) & mask) == 0 {
                return true;
            }
            delay_us(100);
        }
        false
    }

    pub fn write256(&self, addr: u32, data: &[u8; 256]) -> Result<(), &'static str> {
        let mut w = [0u32; 64];
        for i in 0..64 {
            w[i] = u32::from_le_bytes([
                data[i * 4],
                data[i * 4 + 1],
                data[i * 4 + 2],
                data[i * 4 + 3],
            ]);
        }
        self.wmem(0x4000_3000, 0xAAAA);
        self.wmem(0x4002_200C, 0x34);
        self.wmem(0x4002_2010, 1 << 17); // FTER
        self.wmem(0x4002_2014, addr);
        self.wmem(0x4002_2010, (1 << 17) | (1 << 6));
        if !self.wait_flash(1, 500) {
            return Err("fter_tmo");
        }
        self.wmem(0x4002_2010, 1 << 16); // FTPG

        // Fast auto-increment write: c.sw a0,0(a1); c.addi a1,4; c.ebreak
        self.wreg(0x100B, addr);
        self.write_reg(0x20, 0x0591_C188);
        self.write_reg(0x21, 0x0000_9002);
        self.write_reg(0x04, w[0]);
        self.write_reg(0x17, (1 << 16) | (1 << 17) | (1 << 18) | (2 << 20) | 0x100A);
        self.write_reg(0x18, 1);
        for i in 1..64 {
            self.write_reg(0x04, w[i]);
            delay_us(5);
        }
        self.write_reg(0x18, 0);
        if self.wait_abs() != 0 {
            self.wmem(0x4002_2010, 0);
            return Err("wr_abs");
        }

        self.wmem(0x4002_2010, (1 << 16) | (1 << 21)); // PG_STRT
        if !self.wait_flash(1, 500) {
            self.wmem(0x4002_2010, 0);
            return Err("pgstrt_tmo");
        }
        self.wmem(0x4002_2010, 0);

        // Fast auto-increment verify: c.lw a0,0(a1); c.addi a1,4; c.ebreak
        self.wreg(0x100B, addr);
        self.write_reg(0x20, 0x0591_4188);
        self.write_reg(0x21, 0x0000_9002);
        self.write_reg(0x17, (1 << 18) | (2 << 20));
        let _ = self.wait_abs();
        self.write_reg(0x17, (1 << 17) | (1 << 18) | (2 << 20) | 0x100A);
        let _ = self.wait_abs();
        self.write_reg(0x18, 1);
        for i in 0..64 {
            if i == 63 {
                self.write_reg(0x18, 0);
            }
            let v = self.read_reg(0x04).unwrap_or(0xDEAD_BEEF);
            delay_us(5);
            if v != w[i] {
                self.write_reg(0x18, 0);
                return Err("verify");
            }
        }
        self.write_reg(0x18, 0);
        Ok(())
    }

    pub fn resume_reset(&self) {
        self.write_reg(0x10, 0x8000_0001);
        self.write_reg(0x10, 0x8000_0001);
        self.write_reg(0x10, 0x0000_0001);
        self.write_reg(0x10, 0x0000_0003);
        delay_us(10_000);
        self.write_reg(0x10, 0x0000_0001);
        delay_us(10_000);
        self.write_reg(0x10, 0x1000_0001);
        delay_us(5_000);
        self.write_reg(0x10, 0x4000_0001);
    }
}

/// Auto-detects SWDIO/SWCLK orientation on GPIO0/GPIO1 and halts CH32V303.
pub fn attach() -> Result<(Rvswd, u32), ()> {
    for (dio, clk) in [(1u8, 0u8), (0u8, 1u8)] {
        let rv = Rvswd::new(dio, clk);
        if let Ok(st) = rv.halt() {
            rv.latch_power();
            return Ok((rv, st));
        }
    }
    Err(())
}

/// Flashes a staged binary from ESP32 SPI Flash (`stage_offset`) into CH32V303 at `target_addr`.
pub fn flash_from_stage(
    flash: &mut FlashStorage<'_>,
    stage_offset: u32,
    target_addr: u32,
    total_size: u32,
) -> Result<u32, &'static str> {
    let (rv, _st) = attach().map_err(|_| "rvswd_attach")?;
    rv.unlock_flash();
    let ctl = rv.rmem(0x4002_2010);
    if (ctl & 0x80) != 0 {
        return Err("flash_locked");
    }
    let pages = (total_size + 255) / 256;
    let mut buf = [0xFFu8; 256];
    for p in 0..pages {
        let off = p * 256;
        let rem = (total_size - off).min(256) as usize;
        buf.fill(0xFF);
        flash
            .read(stage_offset + off, &mut buf[..rem])
            .map_err(|_| "stage_read")?;
        if buf.iter().all(|&b| b == 0xFF) {
            continue;
        }
        let mut ok = false;
        for _ in 0..3 {
            if rv.write256(target_addr + off, &buf).is_ok() {
                ok = true;
                break;
            }
        }
        if !ok {
            return Err("write256_fail");
        }
    }
    rv.resume_reset();
    Ok(pages)
}
