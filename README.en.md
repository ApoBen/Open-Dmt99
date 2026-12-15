[English](README.en.md) | [Türkçe](README.md)

<h1 align="center">Open-DMT99</h1>

<p align="center">
  Open source firmware, ESP32-C3 wireless companion, and native Android app for the FNIRSI DMT-99 multimeter.<br>
  Clean digital interface · Turkish and English · BLE + Wi-Fi · USB-C drive & bootloader · Retro Console
</p>

<p align="center">
  <img alt="Version" src="https://img.shields.io/badge/version-0.10.0-1f6feb?style=flat-square">
  <img alt="License" src="https://img.shields.io/badge/license-GPL--3.0--or--later-blue?style=flat-square">
  <img alt="Device" src="https://img.shields.io/badge/device-FNIRSI%20DMT--99-1f6feb?style=flat-square">
  <img alt="MCU" src="https://img.shields.io/badge/MCU-CH32V303%20RISC--V-283272?style=flat-square&logo=riscv&logoColor=white">
  <img alt="Companion" src="https://img.shields.io/badge/wireless-ESP32--C3%20Rust-dea584?style=flat-square">
  <img alt="Android" src="https://img.shields.io/badge/app-Kotlin%20Compose-3ddc84?style=flat-square">
</p>

<p align="center">
  <img src="docs/img/boot.gif" width="640" alt="Boot animation: a half wolf, half deer logo in front of a waveform, with the word Türk in Old Turkic letters">
  <br><sub>The device firmware booting in an emulator. The logo is held longer here so it can be read.</sub>
</p>

> **Version 0.10.0:** Runs on a real DMT-99 with persistent settings, USB-C bootloader & FAT16 drive, optional internal ESP32-C3 (BLE + Wi-Fi), and a native Android companion app. **This firmware is not certified — do not trust it on mains voltage, and never touch a conductor because it shows no voltage.**

Docs: [Roadmap (Turkish)](docs/yol-haritasi.md)

---

## What is Open-DMT99?

The DMT-99 has solid hardware (CH32V303RCT6 RISC-V 144 MHz, 320×240 parallel LCD, 8 MiB SPI NOR Flash) behind a cluttered interface. Open-DMT99 replaces the firmware with a calm, readable, strictly digital instrument UI and adds USB-C mass storage, BLE/Wi-Fi telemetry, remote control, and an isolated retro console mode.

| Component | Status |
|---|---|
| DMT-99 Firmware (`v0.10.0`) | Complete: main, large view, graph, mode list, live wire, charging, settings, system info, Classic / Material style, and onboard screenshot gallery (`27/27` ASan/UBSan tests). |
| Drawing Engine | Band-rendered (`24`-line bands, tile dirty-tracking) to fit in 32 KB RAM with zero full-frame buffer. |
| Fonts | `walcf` and `daecer`, drawn from scratch in code with monospaced digits. |
| Persistent Storage | Settings and last mode saved to internal Flash (`0x0803F000`); 48-slot `.BMP` screenshots & 8-slot `.NES` ROMs stored on onboard 8 MiB `W25Q64` SPI Flash. |
| USB-C Bootloader & Drive | `AUTO + POWER` opens a `BOOT` FAT16 drive for 2-second drag-and-drop `.bin` updates; normal USB-C charging exposes the `OPEN-DMT99` FAT16 drive for screenshots and homebrew `.nes` ROMs. |
| ESP32-C3 Companion (`v0.7.4`) | Optional internal Rust (`no_std` / Embassy / `trouble-host`) module wired to the 4-pin RVSWD header: BLE GATT (`Open-DMT99`) + Wi-Fi coex, BLE Wi-Fi provisioning to Flash, fast RLE screenshots, wireless OTA & RVSWD flasher, and low-latency gamepad bridge. |
| Android App (`android/`) | Native Kotlin + Jetpack Compose benchtop-style app (zero emojis, no analog bargraph): BLE-first live meter, 0 ms virtual screen + hardware RLE screenshots, CSV datalogger, full 11-setting live remote control, BLE Wi-Fi setup, OTA center, and virtual + physical Xbox/PS gamepad bridge. Material You style takes its color from the device theme or, optionally, the wallpaper (Android 12+). The Console tab moved from the bottom bar into the Device tab, and a physical Bluetooth gamepad keeps working without opening it. |

## Features & Shortcuts

| Shortcut / Mode | Description |
|---|---|
| `POWER` | Normal multimeter boot: Auto, V DC/AC, mA/A DC/AC, Ω, Continuity, Diode, Capacitance, Hz/Duty, °C, NCV, Live wire. |
| `HOLD` (short / long) | Short press cycles `Off → HOLD → Auto-HOLD → Off`; long press toggles `REL` (relative measurement). |
| `NCV` (long press) | Captures a 320×240 `.BMP` screenshot to onboard 8 MiB Flash (white shutter border flash + beep). |
| `AUTO` (long press) | Opens Settings (language, 9 colour-swatch themes, style (Classic / Material), 2 fonts, brightness, auto-off, start mode, boot screen, buzzer, view, resistor colour code (off by default), Wi-Fi, BLE, **Files** (with **SS** screenshots and **Games** inside), System Info). Deleting a screenshot or ROM always asks `YES / NO` (default `NO`). |
| `AUTO` → Settings → **Style** | **Classic** or **Material** style. The style syncs with the Android app in both directions, together with the theme. |
| `AUTO` → Settings → **View: Large** | Measurement digits span the full width of the screen; the `HV!`, `HOLD` and `REL` line is always visible. |
| `AUTO + POWER` | Enters USB-C **`BOOT`** mass-storage bootloader (copy `app.bin` to flash). |
| `Settings → Files → Games` | Opens the **Games** list (measurement is paused while playing): built-in **VOLT-DOOM: HIGH VOLTAGE** (procedural 3D raycaster + 1-bit PWM synth), a built-in homebrew **NES demo**, and your own **NES** ROMs (NROM / Mapper 0, ≤ 44 KB, 1-bit APU audio, Sprite-0 HUD split, wireless Android/Xbox/PS gamepad support). |
| USB-C (while on) | Charging screen mutes ASIC NCV buzzer and mounts the **`OPEN-DMT99`** FAT16 drive on PC to view/delete `SHOT_XXX.BMP` screenshots or drag-and-drop your own legal/homebrew `.nes` ROMs. |

<p align="center">
  <img src="docs/img/ekranlar-en.png" width="800" alt="Main, graph, settings, live wire and charging screens in different themes">
</p>

These screens are drawn by the firmware UI code running on a PC. [All screenshots](screenshots/).

## Fonts

`walcf` has soft shapes. `daecer` is inspired by the Old Turkic letters of the Orkhon inscriptions. Digits have equal widths, so the reading does not jump as it changes.

<p align="center">
  <img src="docs/img/fonts.png" width="640" alt="Samples of walcf and daecer">
</p>

## Hardware & Optional ESP32-C3 Wiring

<p align="center">
  <img src="docs/img/board-en.jpg" width="800" alt="Labeled photo of the DMT-99 board: main processor, measurement chip, flash, buzzer, fuses, and connection pads">
</p>

If you add an internal **ESP32-C3 SuperMini** for BLE/Wi-Fi, connect only 4 wires to the DMT-99's 4-pin SWD header:

| DMT-99 SWD Pad | CH32V303 Pin | ESP32-C3 SuperMini | Role |
|---|---|---|---|
| Square pad (bottom) | `GND` | `GND` | Ground |
| Middle pads (2 and 3) | `PA13` / `PA14` | `GPIO0` / `GPIO1` | Data: SWDIO / SWCLK. Exact order of these two not verified; the RVSWD flasher auto-detects it, and if no telemetry appears, swap the two wires. |
| Top pad (4) | `3V3` | `3V3` | Power |

**Pad order (the 4 pads next to the buzzer, listed top → bottom):**

```
 [ SWD header, 4 pads ]            ESP32-C3 SuperMini
  top      pad 4  (3V3)   ───────── 3V3
           pad 3  (data)  ───────── GPIO0 or GPIO1
           pad 2  (data)  ───────── GPIO1 or GPIO0
  bottom   pad 1  square (GND) ──── GND
```

<p align="center"><img src="docs/img/esp32-c3-baglanti.webp" width="420" alt="Opened DMT-99: ESP32-C3 SuperMini insulated with black tape, wired to the SWD pads with 4 wires"><br><sub>ESP32-C3 SuperMini installed: the module is wrapped in black tape and its 4 wires are soldered to the SWD pads next to the buzzer.</sub></p>

> The square pad is **GND**. Double-check `GND` and `3V3` with a multimeter before powering; a swapped `3V3`/`GND` will destroy the ESP32-C3.

> Wi-Fi credentials do **not** need to be hardcoded at build time. Flash the ESP32-C3, connect over BLE (`Open-DMT99`, GATT service `d9900001-0000-1000-8000-00805f9b34fb`), and configure Wi-Fi from the Android app's **Device** tab (saved to ESP32 Flash).

## Architecture

| Path | Purpose |
|---|---|
| `ui/` | Hardware-independent C11 UI, themes, fonts, and state machine |
| `meter/` | Measurement ASIC packet decoder, smart auto-mode, and fast continuity |
| `power/` | Battery voltage curve, auto-dim, and auto power-off |
| `hw/` | CH32V303 startup, LCD/keys/PWM/UART/ADC drivers, `W25Q64` SPI Flash, USB FAT16 drive (`OPEN-DMT99`), onboard SS gallery & Console launcher, ESP32 link |
| `boot/` | Standalone USB-C FAT16 MSC bootloader (`BOOT` drive) |
| `game/` | Procedural 3D raycaster (`voltdoom.c`) and minimal NES emulator (`nes.c`, no copyrighted ROMs) |
| `esp32/` | Rust (`no_std`) ESP32-C3 BLE GATT + Wi-Fi + RLE screenshot + OTA + RVSWD flasher + gamepad bridge |
| `android/` | Native Kotlin / Jetpack Compose Android companion app |
| `host/` & `tests/` | PC simulator and 27 ASan/UBSan unit tests |
| `tools/` & `assets/` | Font, logo, and screenshot generators |

## Build

```sh
# 1. Host unit tests (27 suites with ASan + UBSan)
make test

# 2. DMT-99 firmware & bootloader (CROSS = rv32imac gcc prefix)
make app  CROSS=riscv32-esp-elf-    # -> build/app.bin
make boot CROSS=riscv32-esp-elf-    # -> build/boot.bin

# 3. Optional ESP32-C3 wireless companion (Rust nightly/riscv32imc)
cd esp32 && cargo build --release

# 4. Android companion app (Gradle 8.11.1 + JDK 17 + Android SDK; no gradlew in android/)
cd android && gradle assembleDebug
```

## Safety

- **No certification / warranty:** This firmware is uncertified and provided as-is. A wrong or delayed reading can cause injury or death. Do not use it to verify absence of voltage ("dead circuit" testing) on mains or high-energy circuits until independently verified against a calibrated reference meter.
- **Never measure while USB-C is connected:** When plugged into a PC or charger (`OPEN-DMT99` drive, `BOOT` mode, or charging screen), the meter's `COM`/GND is referenced to USB ground. The charging screen does **not** electrically disconnect the probes — touching mains or non-isolated circuits can destroy your PC or cause electric shock.
- **Internal ESP32-C3 modification voids CAT rating:** Adding an internal ESP32-C3 SuperMini places low-voltage wiring inside the enclosure. Keep all wires well away from the input jacks and fuses and insulate them thoroughly; treat the modified meter as unrated for CAT II/III high-energy mains work.
- **`REL` and `HOLD` modes:** In `REL` mode a live high voltage can display `0.00 V` (the `HV!` badge still triggers from the raw voltage, never assume `0.00 V` means safe). If `HOLD` or `Auto-HOLD` is active and live hazardous voltage (`>= 30 V AC` or `>= 60 V DC`) is detected, firmware `v0.8.4+` automatically releases `HOLD`, beeps, and displays the live `HV!` reading.
- **Games and `BOOT` (`AUTO + POWER`) modes:** Measurement and `HV!` warnings are completely disabled in these modes — always unplug test probes before entering them.

## Installation, Risks & Disclaimer

> [!WARNING]
> This is **not** the original FNIRSI software and **not** the original bootloader. Installing it replaces the factory firmware **and** the factory bootloader, voids any warranty, and offers **no protection guarantee** of any kind (no input-protection, safety or accuracy guarantee). You do this entirely at your own risk; a failed or interrupted flash can leave the meter unbootable.

- **Back up first.** Before flashing, dump your meter's original flash (SWD programmer such as WCH-LinkE) and keep the file. The original firmware is **not** distributed here, so this backup is the only way back to stock.
- **Bootloader:** Open-DMT99 ships and recommends its own USB-C `BOOT` bootloader (`boot/`, `AUTO + POWER`); this is the only setup that has been tested. Compatibility with the stock FNIRSI bootloader is **untested** (the author has no copy of it), so do not rely on it.
- **Not a safety instrument.** Input protection is the hardware's own; this firmware cannot add any. See [Safety](#safety).
- **Games / NES:** No ROMs are included. Use only homebrew or ROMs you legally own. NES is a registered trademark of Nintendo; the project is unaffiliated.

## License

Open-DMT99 is licensed under [GPL-3.0-or-later](LICENSE). The measurement packet parser and captured packets come from [POTAT-99](https://github.com/smhgzll/dmt-99-multimeter-custom-firmware) under the [MIT license](third_party/potat99/LICENSE).

This project is not affiliated with or endorsed by FNIRSI. The names FNIRSI and DMT-99 only identify the compatible device. The repository contains **no FNIRSI code, images, firmware files, or copyrighted NES ROMs**. The NES emulator in `game/nes.c` is an independent minimal Mapper-0 implementation written for this project from public NESdev documentation; no third-party emulator source code was copied.
